#include <doctest/doctest.h>

#include <Core/PlatformInfo.h>

#ifdef THN_PLATFORM_MACOS

#include <Metal/Metal.hpp>
#include <Platform/Graphics/Metal/MetalBuffers.h>

using namespace Thane;

namespace {
    struct Draws {
        MTL::CommandQueue* Queue = nullptr;

        Draws() {
            if (MTL::Device* device = MTL::CreateSystemDefaultDevice())
                Queue = device->newCommandQueue();
        }

        ~Draws() {
            if (Queue)
                Queue->release();
        }

        MTL::CommandBuffer* Start(const MetalVertexBuffer& vertices) {
            MTL::CommandBuffer* commands = Queue->commandBuffer();
            vertices.GetMemory().CountDraw(commands);

            return commands;
        }

        static void Finish(MTL::CommandBuffer* commands) {
            commands->commit();
            commands->waitUntilCompleted();
        }
    };

    int GetNumber(MTL::Buffer* buffer, int index) { return ((int*)buffer->contents())[index]; }
}

TEST_SUITE("Vertex buffer on the Mac") {
    TEST_CASE("Swapping memory leaves alone what an unfinished draw reads") {
        Draws draws;
        if (!draws.Queue)
            return;

        MetalVertexBuffer vertices(2 * sizeof(int));
        int number = 1;
        vertices.SetData(&number, sizeof(int), 0);

        MTL::Buffer* first = vertices.GetMemory().Buffer;
        MTL::CommandBuffer* draw = draws.Start(vertices);

        vertices.SwapMemory();
        number = 2;
        vertices.SetData(&number, sizeof(int), 0);
        CHECK(vertices.GetMemory().Buffer != first);
        CHECK(vertices.GetMemory().Buffer->length() == first->length());
        CHECK(GetNumber(first, 0) == 1);

        Draws::Finish(draw);
        vertices.SwapMemory();
        CHECK(vertices.GetMemory().Buffer == first);
    }

    TEST_CASE("Memory is free only after every draw that reads it") {
        Draws draws;
        if (!draws.Queue)
            return;

        MetalVertexBuffer vertices(sizeof(int));
        MTL::Buffer* first = vertices.GetMemory().Buffer;
        MTL::CommandBuffer* world = draws.Start(vertices);
        MTL::CommandBuffer* overlay = draws.Start(vertices);

        Draws::Finish(world);
        vertices.SwapMemory();
        CHECK(vertices.GetMemory().Buffer != first);

        Draws::Finish(overlay);
        vertices.SwapMemory();
        CHECK(vertices.GetMemory().Buffer == first);
    }

    TEST_CASE("Without an unfinished draw, a swap needs no new memory") {
        if (!Draws().Queue)
            return;

        MetalVertexBuffer vertices(sizeof(int));
        MTL::Buffer* first = vertices.GetMemory().Buffer;
        vertices.SwapMemory();
        CHECK(vertices.GetMemory().Buffer == first);
    }

    TEST_CASE("Data goes where the offset says") {
        if (!Draws().Queue)
            return;

        MetalVertexBuffer vertices(2 * sizeof(int));
        int numbers[] = { 1, 2, 3 };
        vertices.SetData(numbers, 2 * sizeof(int), 0);
        vertices.SetData(&numbers[2], sizeof(int), sizeof(int));
        CHECK(GetNumber(vertices.GetMemory().Buffer, 0) == 1);
        CHECK(GetNumber(vertices.GetMemory().Buffer, 1) == 3);
    }
}

#endif
