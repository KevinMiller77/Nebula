#include "FrameCapture.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <algorithm>
#include <deque>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include <Utils/Logging.h>

namespace Nebula {
    namespace {
        struct PendingFrame {
            uint8_t* Pixels = nullptr;
            std::function<void()> Release;
            uint32_t Width;
            uint32_t Height;
            FrameCapture::Layout Layout;
            bool FlipY;
            uint64_t Index;
        };

        // A Debug-built PNG encoder takes over a second per Retina frame, so several workers share the queue
        class Writer {
        public:
            ~Writer() {
                {
                    std::lock_guard<std::mutex> lock(m_Mutex);
                    m_Stop = true;
                }
                m_Wake.notify_all();

                for (std::thread& thread : m_Threads)
                    thread.join();
            }

            void Start(std::filesystem::path dir) {
                m_Dir = std::move(dir);

                // Speed over size: one fixed row filter and light compression
                stbi_write_force_png_filter = 1;
                stbi_write_png_compression_level = 1;

                unsigned count = std::max(1u, std::min(6u, std::thread::hardware_concurrency() / 2));
                for (unsigned i = 0; i < count; i++)
                    m_Threads.emplace_back([this] { Run(); });
                m_MaxQueued = count * 2 + 2;
            }

            void Push(PendingFrame frame) {
                {
                    std::lock_guard<std::mutex> lock(m_Mutex);
                    if (m_Queue.size() >= m_MaxQueued) {
                        if (m_Dropped++ == 0)
                            LOG_WRN("[FrameCapture] Disk can't keep up; dropping frames\n");
                        if (frame.Release)
                            frame.Release();
                        return;
                    }
                    m_Queue.push_back(std::move(frame));
                }
                m_Wake.notify_one();
            }

        private:
            void Run() {
                while (true) {
                    PendingFrame frame;
                    {
                        std::unique_lock<std::mutex> lock(m_Mutex);
                        m_Wake.wait(lock, [this] { return m_Stop || !m_Queue.empty(); });
                        if (m_Queue.empty())
                            return;

                        frame = std::move(m_Queue.front());
                        m_Queue.pop_front();
                    }

                    Write(frame);
                    if (frame.Release)
                        frame.Release();
                }
            }

            void Write(PendingFrame& frame) {
                uint8_t* pixels = frame.Pixels;
                size_t size = (size_t)frame.Width * frame.Height * 4;

                if (frame.Layout == FrameCapture::Layout::BGRA) {
                    for (size_t i = 0; i < size; i += 4)
                        std::swap(pixels[i], pixels[i + 2]);
                }

                // The window is opaque; keep stray alpha out of the file
                for (size_t i = 3; i < size; i += 4)
                    pixels[i] = 255;

                char name[32];
                std::snprintf(name, sizeof(name), "frame_%06llu.png", (unsigned long long)frame.Index);
                std::string file = (m_Dir / name).string();

                int stride = (int)frame.Width * 4;
                const uint8_t* first = pixels;
                if (frame.FlipY) {
                    first += (size_t)stride * (frame.Height - 1);
                    stride = -stride;
                }

                if (!stbi_write_png(file.c_str(), (int)frame.Width, (int)frame.Height, 4, first, stride))
                    LOG_ERR("[FrameCapture] Could not write %s\n", file.c_str());
            }

            std::filesystem::path m_Dir;
            std::vector<std::thread> m_Threads;
            size_t m_MaxQueued = 0;
            std::mutex m_Mutex;
            std::condition_variable m_Wake;
            std::deque<PendingFrame> m_Queue;
            bool m_Stop = false;
            uint64_t m_Dropped = 0;
        };

        bool s_Enabled = false;
        std::chrono::steady_clock::duration s_Interval;
        std::chrono::steady_clock::time_point s_LastCapture;
        std::atomic<uint64_t> s_NextIndex = 0;
        bool s_Requested = false;

        Writer& GetWriter() {
            static Writer writer;
            return writer;
        }

        std::filesystem::path DefaultDir() {
            std::time_t now = std::time(nullptr);
            char stamp[32];
            std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", std::localtime(&now));
            return std::filesystem::current_path() / "NebulaCaptures" / stamp;
        }
    }

    void FrameCapture::Init() {
        const char* enabled = std::getenv("NEBULA_DEBUG_CAP_ENABLED");
        if (!enabled || std::string(enabled) != "1")
            return;

        double fps = 10.0;
        if (const char* value = std::getenv("NEBULA_DEBUG_CAP_FPS")) {
            char* end = nullptr;
            double parsed = std::strtod(value, &end);
            if (end != value && parsed >= 0.0)
                fps = parsed;
            else
                LOG_WRN("[FrameCapture] Ignoring NEBULA_DEBUG_CAP_FPS=%s, using 10\n", value);
        }

        const char* dirValue = std::getenv("NEBULA_DEBUG_CAP_DIR");
        std::filesystem::path dir = dirValue ? std::filesystem::path(dirValue) : DefaultDir();

        std::error_code error;
        std::filesystem::create_directories(dir, error);
        if (error) {
            LOG_ERR("[FrameCapture] Could not create %s: %s\n", dir.string().c_str(), error.message().c_str());
            return;
        }

        s_Interval = fps > 0.0
            ? std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(1.0 / fps))
            : std::chrono::steady_clock::duration::max();
        s_LastCapture = fps > 0.0 ? std::chrono::steady_clock::now() - s_Interval : std::chrono::steady_clock::time_point();
        s_Enabled = true;

        GetWriter().Start(dir);
        LOG_INF("[FrameCapture] Writing %.1f fps to %s\n", fps, dir.string().c_str());
    }

    bool FrameCapture::IsEnabled() {
        return s_Enabled;
    }

    bool FrameCapture::ShouldCapture() {
        if (!s_Enabled)
            return false;

        auto now = std::chrono::steady_clock::now();
        if (!s_Requested && now - s_LastCapture < s_Interval)
            return false;

        s_Requested = false;

        s_LastCapture = now;
        return true;
    }

    void FrameCapture::RequestCapture() {
        s_Requested = true;
    }

    void FrameCapture::Submit(uint8_t* pixels, uint32_t width, uint32_t height, Layout layout, bool flipY, std::function<void()> release) {
        if (!s_Enabled || !pixels || width == 0 || height == 0) {
            if (release)
                release();
            return;
        }

        GetWriter().Push({ pixels, std::move(release), width, height, layout, flipY, s_NextIndex++ });
    }

    void FrameCapture::Submit(std::vector<uint8_t> pixels, uint32_t width, uint32_t height, Layout layout, bool flipY) {
        if (pixels.size() < (size_t)width * height * 4)
            return;

        auto owned = new std::vector<uint8_t>(std::move(pixels));
        Submit(owned->data(), width, height, layout, flipY, [owned] { delete owned; });
    }
}
