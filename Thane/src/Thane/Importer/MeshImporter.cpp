#include "MeshImporter.h"

#include <fstream>

#include <Utils/UniqueName.h>

namespace Thane {
    namespace Importer {
        static constexpr char s_DefaultNodeName[] = "Node";

        namespace MtlKeywords {
            constexpr char NewMaterial[]         = "newmtl";
            constexpr char Illumination[]        = "illum";

            constexpr char Ambient[]             = "Ka";
            constexpr char Diffuse[]             = "Kd";
            constexpr char Specular[]            = "Ks";
            constexpr char Emissive[]            = "Ke";

            constexpr char RefractionIndex[]     = "Ni";
            constexpr char SpecularExponent[]    = "Ns";

            constexpr char Dissolve[]            = "d";
            constexpr char Transparency[]        = "Tr";
            constexpr char TransmissionFilter[]  = "Tf";
            constexpr char XYZ[]                 = "xyz";

            constexpr char AmbientMap[]          = "map_Ka";
            constexpr char DiffuseMap[]          = "map_Kd";
            constexpr char SpecularMap[]         = "map_Ks";
            constexpr char EmissiveMap[]         = "map_Ke";

            constexpr char SpecularExponentMap[] = "map_Ns";
            constexpr char DissolveMap[]         = "map_d";
            constexpr char BumpMap[]             = "map_bump";
            constexpr char Bump[]                = "bump";
        }

        namespace ObjKeywords {
            constexpr char MaterialLibrary[] = "mtllib";
            constexpr char UseMaterial[]     = "usemtl";

            constexpr char Vertex[]          = "v";
            constexpr char TexCoord[]        = "vt";
            constexpr char Normal[]          = "vn";
            constexpr char ParameterVertex[] = "vp";

            constexpr char Object[]          = "o";
            constexpr char Group[]           = "g";
            constexpr char Face[]            = "f";
            constexpr char Line[]            = "l";

            constexpr char Smoothing[]       = "s";
            constexpr char On[]              = "1";
        }

        namespace MeshExtensions {
            constexpr char FBX[] = "fbx";
            constexpr char OBJ[] = "obj";
        }

        void TokenizeLine(std::vector<std::string>& tokenDst, const std::string& line) {
            std::string currentToken;
            for (char i : line) {
                switch (i) {
                    case ('\r'):
                    case ('\n'):
                    case(' '): {
                        if (currentToken.size() != 0) {
                            tokenDst.push_back(currentToken);
                            currentToken = "";
                        }
                        break;
                    }
                    default: {
                        currentToken += i;
                    }
                }
            }
            if (currentToken.size()) {
                tokenDst.push_back(currentToken);
            }
        }

        // Returns is the special case is true where v1//vn1
        void TokenizeFace(std::vector<std::vector<int>>& tokenDst, const std::vector<std::string>& tokensRepresentingFace, uint32_t firstTokenOffset) {
            std::vector<int> currentOutputTokenSet;

            for (int unformattedTokenIDX = firstTokenOffset; unformattedTokenIDX < tokensRepresentingFace.size(); unformattedTokenIDX++) {
                // This is one group of face defs ie. 1/1/1
                std::string currentInputTokenSet = tokensRepresentingFace[unformattedTokenIDX]; 
                std::string currentOutputNumberAsStr;
                for (char i : currentInputTokenSet) {
                    switch (i) {
                        case('/'): {
                            if (currentOutputNumberAsStr.size() != 0) {
                                currentOutputTokenSet.push_back(std::stoi(currentOutputNumberAsStr) - 1);
                                currentOutputNumberAsStr = "";
                            }
                            break;
                        }
                        default: {
                            currentOutputNumberAsStr.push_back(i);
                        }
                    }
                }
                // Wrap up the last subtoken if exists
                if (currentOutputNumberAsStr.size()) {
                    currentOutputTokenSet.push_back(std::stoi(currentOutputNumberAsStr) - 1);
                }

                tokenDst.push_back(currentOutputTokenSet);
                currentOutputTokenSet = std::vector<int>();
            }
        }

        // FBX
        Ref<iMeshScene> ImportMesh_FBX(const std::string& filepath) {
            LOG_ERR("[Mesh Importer] FBX IS NOT CURRENTLY SUPPORTED\n");
            return nullptr;
        }

        /* Tokens
            mtllib - load lib
            usemtl - use material for following obj
            o - start object
            s - smooth shading (bool - 1/off)
        */
        // OBJ

        bool LoadMaterialMap(Ref<iMeshMaterial> material, iMeshMaterialFlags flag, const std::string& filepath) {
            if(!VFS::Exists(filepath, true)) {
                LOG_ERR("[Mesh Importer] Could not load texture for material: %s\n", filepath.c_str());
                return false;
            }

            material->AddFlag(flag);

            iMeshTexture tex;
            tex.mPath = filepath;
            tex.mType = GetTextureTypeFromFlag(flag);

            material->mNumTextures++;
            material->mTextures.push_back(tex);

            return true;
        }

        bool LoadMaterialsFromFile(Ref<iMeshScene> scene, const std::string& filepath) {
            std::string currentDirectory = std::filesystem::path(filepath).parent_path().string() + "/";

            std::ifstream matFile;
            matFile.open(filepath, std::ios::in);

            if (!matFile.is_open()) {
                LOG_ERR("[Mesh Importer] Error opening obj mat file: %s\n", filepath.c_str());
                return false;
            }

            Ref<iMeshMaterial> currentMaterialRef = CreateRef<iMeshMaterial>();

            bool MaterialOpen = false;
            std::string currentLine;
            while( std::getline(matFile, currentLine) ) {
                // Tokenize the current line
                std::vector<std::string> tokensOnLine;
                TokenizeLine(tokensOnLine, currentLine);

                if (tokensOnLine.size() == 0) {
                    continue;
                }

                if (tokensOnLine[0][0] == '#') {
                    continue;
                }

                // Push the last material to the scene and start a new one
                if (tokensOnLine[0] == MtlKeywords::NewMaterial) {
                    if (MaterialOpen) {
                        scene->mNumMaterials++;
                        scene->mMaterials.push_back(currentMaterialRef);

                    }

                    currentMaterialRef = CreateRef<iMeshMaterial>();
                    currentMaterialRef->mName = tokensOnLine.at(1);
                    MaterialOpen = true;
                }
                else if (tokensOnLine[0] == MtlKeywords::Ambient) {
                    currentMaterialRef->AddFlag(iMeshMaterialFlags::AmbientColor);
                    currentMaterialRef->mAmbientColor = { std::stof(tokensOnLine.at(1)), std::stof(tokensOnLine.at(2)), std::stof(tokensOnLine.at(3)) } ;                   
                }
                else if (tokensOnLine[0] == MtlKeywords::Diffuse) {
                    currentMaterialRef->AddFlag(iMeshMaterialFlags::DiffuseColor);
                    currentMaterialRef->mDiffuseColor = { std::stof(tokensOnLine.at(1)), std::stof(tokensOnLine.at(2)), std::stof(tokensOnLine.at(3)) } ; 
                }
                else if (tokensOnLine[0] == MtlKeywords::Specular) {
                    currentMaterialRef->AddFlag(iMeshMaterialFlags::SpecularColor);
                    currentMaterialRef->mDiffuseColor = { std::stof(tokensOnLine.at(1)), std::stof(tokensOnLine.at(2)), std::stof(tokensOnLine.at(3)) } ; 
                }
                else if (tokensOnLine[0] == MtlKeywords::Emissive) {
                    currentMaterialRef->AddFlag(iMeshMaterialFlags::EmissiveColor);
                    currentMaterialRef->mEmissiveColor = { std::stof(tokensOnLine.at(1)), std::stof(tokensOnLine.at(2)), std::stof(tokensOnLine.at(3)) } ; 
                }
                else if (tokensOnLine[0] == MtlKeywords::RefractionIndex) {
                    currentMaterialRef->AddFlag(iMeshMaterialFlags::RefractionIndex);
                    currentMaterialRef->mSpecular = std::stof(tokensOnLine.at(1));
                }
                else if (tokensOnLine[0] == MtlKeywords::SpecularExponent) {
                    currentMaterialRef->AddFlag(iMeshMaterialFlags::SpecularHighlights);
                    currentMaterialRef->mSpecular = std::stof(tokensOnLine.at(1));
                }
                else if (tokensOnLine[0] == MtlKeywords::Dissolve) {
                    currentMaterialRef->AddFlag(iMeshMaterialFlags::RefractionIndex);
                    currentMaterialRef->mSpecular = std::stof(tokensOnLine.at(1));
                }
                else if (tokensOnLine[0] == MtlKeywords::Transparency) {
                    currentMaterialRef->AddFlag(iMeshMaterialFlags::RefractionIndex);
                    currentMaterialRef->mSpecular = 1.0f - std::stof(tokensOnLine.at(1));
                    
                }
                else if (tokensOnLine[0] == MtlKeywords::TransmissionFilter) {
                    currentMaterialRef->AddFlag(iMeshMaterialFlags::TransmissionColor);
                    // Fuck this
                    if (tokensOnLine.at(1) == MtlKeywords::XYZ) {
                        if (tokensOnLine.size() == 5) {
                            currentMaterialRef->mDiffuseColor = { std::stof(tokensOnLine.at(2)), std::stof(tokensOnLine.at(3)), std::stof(tokensOnLine.at(4)) } ; 
                        } else {
                            currentMaterialRef->mDiffuseColor = { std::stof(tokensOnLine.at(1)), std::stof(tokensOnLine.at(1)), std::stof(tokensOnLine.at(1)) } ; 
                        }
                    } else {
                        currentMaterialRef->mDiffuseColor = { std::stof(tokensOnLine.at(1)), std::stof(tokensOnLine.at(2)), std::stof(tokensOnLine.at(3)) } ; 
                    }
                }
                else if (tokensOnLine[0] == MtlKeywords::Illumination) {
                    currentMaterialRef->AddFlag(iMeshMaterialFlags::Illumination);
                    currentMaterialRef->mIlluminationModel = std::stof(tokensOnLine.at(1));
                }
                else if (tokensOnLine[0] == MtlKeywords::AmbientMap) {
                    LoadMaterialMap(currentMaterialRef, iMeshMaterialFlags::AmbientMap, currentDirectory + tokensOnLine.at(1));
                }
                else if (tokensOnLine[0] == MtlKeywords::EmissiveMap) {
                    LoadMaterialMap(currentMaterialRef, iMeshMaterialFlags::EmissiveMap, currentDirectory + tokensOnLine.at(1));
                }
                else if (tokensOnLine[0] == MtlKeywords::DiffuseMap) {
                    LoadMaterialMap(currentMaterialRef, iMeshMaterialFlags::DiffuseMap, currentDirectory + tokensOnLine.at(1));
                }
                else if (tokensOnLine[0] == MtlKeywords::SpecularMap) {
                    LoadMaterialMap(currentMaterialRef, iMeshMaterialFlags::SpecularColorMap, currentDirectory + tokensOnLine.at(1));
                }
                else if (tokensOnLine[0] == MtlKeywords::SpecularExponentMap) {
                    LoadMaterialMap(currentMaterialRef, iMeshMaterialFlags::SpecularHighlightMap, currentDirectory + tokensOnLine.at(1));
                }
                else if (tokensOnLine[0] == MtlKeywords::DissolveMap) {
                    LoadMaterialMap(currentMaterialRef, iMeshMaterialFlags::AlphaMap, currentDirectory + tokensOnLine.at(1));
                }
                else if (tokensOnLine[0] == MtlKeywords::BumpMap || tokensOnLine[0] == MtlKeywords::Bump) {
                    LoadMaterialMap(currentMaterialRef, iMeshMaterialFlags::BumpMap, currentDirectory + tokensOnLine.at(1));
                } 
            }

            if (MaterialOpen) {
                scene->mNumMaterials++;
                scene->mMaterials.push_back(currentMaterialRef);
            }

            return true;
        }

        std::vector<Ref<iMeshFace>> ParseFaces(const std::vector<std::string>& tokensOnLine, bool smoothingEnabled, Ref<iMeshNode> node) {
            std::vector<Ref<iMeshFace>> outFaces;

            int numberOfIndicesInFace = tokensOnLine.size() - 1;
            bool texCoordsSkipped = tokensOnLine.at(1).find("//") != std::string::npos;

            std::vector<std::vector<int>> formattedFaceIndices;
            TokenizeFace(formattedFaceIndices, tokensOnLine, 1);

            int numVertices = formattedFaceIndices.size();
            node->mNumVertices += numVertices;
            
            // Do the faces in batches of 3 all the time
            bool hasTexCoord = texCoordsSkipped ? false : formattedFaceIndices.at(0).size() > 1;
            bool hasNormal = texCoordsSkipped || formattedFaceIndices.at(0).size() == 3;

            uint32_t posIdx = 0;
            uint32_t texIdx = 1;
            uint32_t normalIdx = hasTexCoord ? 2 : 1;

            for (int i = 0; i < numVertices - 2; i++) {
                Ref<iMeshFace> face = CreateRef<iMeshFace>();
                bool generateNormals = true;

                face->mPositionIndices.push_back(formattedFaceIndices.at(0).at(posIdx));
                face->mPositionIndices.push_back(formattedFaceIndices.at(i + 1).at(posIdx));
                face->mPositionIndices.push_back(formattedFaceIndices.at(i + 2).at(posIdx));
                    
                if (hasTexCoord) {
                    face->mTexCoordIndices.push_back(formattedFaceIndices.at(0).at(texIdx));
                    face->mTexCoordIndices.push_back(formattedFaceIndices.at(i + 1).at(texIdx));
                    face->mTexCoordIndices.push_back(formattedFaceIndices.at(i + 2).at(texIdx));
                }
                if (hasNormal) {
                    face->mVertexNormalIndices.push_back(formattedFaceIndices.at(0).at(normalIdx));
                    face->mVertexNormalIndices.push_back(formattedFaceIndices.at(i + 1).at(normalIdx));
                    face->mVertexNormalIndices.push_back(formattedFaceIndices.at(i + 2).at(normalIdx));
                }
                face->mNumIndices += 3;

                // Calculate Normal, Tangent, and Bitangent here
                face->smoothingEnabled = smoothingEnabled;
                face->generatedNormals = generateNormals;
                outFaces.push_back(face);
            }
            return outFaces;

            /*
            int numVertices = formattedFaceIndices.size();
            node->mNumVertices += numVertices;
            // Do the faces in batches of 3 all the time
            for (int i = 0; i < numVertices - 2; i++) {
                Ref<iMeshFace> face = CreateRef<iMeshFace>();
                face->mPositionIndices.push_back(formattedFaceIndices[0][0]);
 
                face->mVertexNormalIndices.push_back(formattedFaceIndices[i + 1][1]);
 
                face->mNumIndices++;

                face->smoothingEnabled = smoothingEnabled;
                outFaces.push_back(face);
            }

            return outFaces; */
        }

        Ref<iMeshScene> ImportMesh_OBJ(const std::string& filepath) {
            std::string currentDirectory = std::filesystem::path(filepath).parent_path().string() + "/";
            std::string fileNameNoExt = std::filesystem::path(filepath).stem().string();

            Ref<iMeshScene> outMeshScene = CreateRef<iMeshScene>();

            std::ifstream objFile;
            objFile.open(filepath, std::ios::in);

            if (!objFile.is_open()) {
                return nullptr;
            }

            // Root takes all base information (this is the submeshes library of vertex info)
            // Mesh only has faces (makes sense, right)

            Ref<iMeshRoot> rootNodeRef = CreateRef<iMeshRoot>();
            rootNodeRef->mName = fileNameNoExt;

            Ref<iMeshMaterial> currentMatRef = CreateRef<iMeshMaterial>();
            Ref<iMeshNode> currentSubNodeRef = CreateRef<iMeshNode>();

            bool verticesGivenBeforeASubMesh = false;
            std::vector<Vec3f> l_Vertices;
            std::vector<Vec2f> l_TexCoords;
            std::vector<Vec3f> l_VertexNormals;

            bool smoothingEnabled = false;

            bool NodeOpen = false;

            auto l_CheckAndSubmitNode = [&NodeOpen, &outMeshScene, &currentSubNodeRef]() {
                if (NodeOpen) {
                    outMeshScene->mNumMeshes++;
                    outMeshScene->mMeshes.push_back(currentSubNodeRef);
                    NodeOpen = false;
                }
            };
            auto l_InitNewNode = [&NodeOpen, &outMeshScene, &currentSubNodeRef](const std::string& name) {
                if (NodeOpen) {
                    LOG_ERR("[Mesh Importer] New node attempted to be initialized but the previous was not closed!\n");
                    return;
                }
                else {
                    UniqueName unique(name, s_DefaultNodeName);
                    for (const Ref<iMeshNode>& node : outMeshScene->mMeshes)
                        unique.Avoid(node->mName);

                    currentSubNodeRef = CreateRef<iMeshNode>();
                    currentSubNodeRef->mName = unique.Get();

                    NodeOpen = true;
                }
            };

            std::string currentLine;
            while( std::getline(objFile, currentLine) ) {
                // Tokenize the current line
                std::vector<std::string> tokensOnLine;
                TokenizeLine(tokensOnLine, currentLine);

                // Throw away empty lines and comments
                if (!tokensOnLine.size()) {
                    continue;
                }
                if (tokensOnLine[0][0] == '#') {
                    continue;
                }

                // Scene and Root Node parameters
                if (tokensOnLine[0] == ObjKeywords::MaterialLibrary) {
                    std::string matPath = currentDirectory + tokensOnLine.at(1);
                    if(!VFS::Exists(matPath, true)) {
                        LOG_ERR("[Mesh Importer] Material in obj did not exist: %s\n", matPath.c_str());
                        continue;
                    }

                    if (!LoadMaterialsFromFile(outMeshScene, matPath)) {
                        LOG_ERR("[Mesh Importer] Error occured adding a material to MeshScene!\n");
                    }
                }
                else if (tokensOnLine[0] == ObjKeywords::Vertex) {
                    rootNodeRef->mNumPositions++;
                    rootNodeRef->mPositions.push_back({ std::stof(tokensOnLine.at(1)), std::stof(tokensOnLine.at(2)), std::stof(tokensOnLine.at(3)) });                    
                }
                else if (tokensOnLine[0] == ObjKeywords::TexCoord) {
                    rootNodeRef->mTextureCoords[0].push_back({ std::stof(tokensOnLine.at(1)), std::stof(tokensOnLine.at(2)) });
                }
                else if (tokensOnLine[0] == ObjKeywords::Normal) {
                    rootNodeRef->mNumNormals++;
                    rootNodeRef->mNormals.push_back({ std::stof(tokensOnLine.at(1)), std::stof(tokensOnLine.at(2)), std::stof(tokensOnLine.at(3)) });
                }
                else if (tokensOnLine[0] == ObjKeywords::ParameterVertex) {
                    rootNodeRef->mNumFreeforms++;
                    rootNodeRef->mFreeforms.push_back({ std::stof(tokensOnLine.at(1)), std::stof(tokensOnLine.at(2)), std::stof(tokensOnLine.at(3)) });
                }
                else if (tokensOnLine[0] == ObjKeywords::Line) {
                    //TODO: Implement Lines
                    uint32_t numLineIndices = tokensOnLine.size() - 1;
                    uint32_t setsOfLines = numLineIndices / 2;

                    for (uint32_t set = 0; set < setsOfLines; set++) {
                        rootNodeRef->mNumLineVertexSets++;
                        rootNodeRef->mLineVertices.push_back({ std::stoi(tokensOnLine.at((set * 2) + 1)), std::stoi(tokensOnLine.at((set * 2) + 2)) });
                    }
                }

                // Sub Mesh parameters
                else if (tokensOnLine[0] == ObjKeywords::UseMaterial) {
                    currentSubNodeRef->mMaterialIndex = outMeshScene->GetMaterialIndex(tokensOnLine.at(1));
                }
                // O Means start a new mesh but sometimes doesn't exist!
                else if (tokensOnLine[0] == ObjKeywords::Object || tokensOnLine[0] == ObjKeywords::Group) {
                    l_CheckAndSubmitNode();
                    l_InitNewNode(tokensOnLine.at(1));
                }
                else if (tokensOnLine[0] == ObjKeywords::Smoothing) {
                    smoothingEnabled = tokensOnLine.at(1) == ObjKeywords::On ? true : false;
                }
                else if (tokensOnLine[0] == ObjKeywords::Face) {
                    if (!NodeOpen) {
                        l_InitNewNode(s_DefaultNodeName);
                    }

                    std::vector<Ref<iMeshFace>> parsedFaces = ParseFaces(tokensOnLine, smoothingEnabled, currentSubNodeRef);

                    for (Ref<iMeshFace> parsedFace : parsedFaces) {
                        if (parsedFace) {
                            currentSubNodeRef->mNumFaces++;
                            currentSubNodeRef->mFaces.push_back(parsedFace);

                            // Generate Normals
                            if (parsedFace->generatedNormals) {
                                // NOT YET IMPLEMENTED AS YOU CAN SEE
                            }
                        }
                    }
                }
            }
            objFile.close();

            l_CheckAndSubmitNode();

            outMeshScene->mRootNode = rootNodeRef;
            return outMeshScene;
        }

        Ref<MeshFile> s_ImportMesh(const std::string& filepath) {
            Ref<MeshFile> out = CreateRef<MeshFile>();

            out->type = FileType::Mesh;
            out->filepath = filepath;

            const std::string ext = filepath.substr(filepath.size() - 3);
            if (ext == MeshExtensions::FBX) {
                out->meshScene = ImportMesh_FBX(filepath);
                return out;
            }
            if (ext == MeshExtensions::OBJ) {
                out->meshScene = ImportMesh_OBJ(filepath);
                return out;    
            }

            return nullptr;
        }
    } 
}