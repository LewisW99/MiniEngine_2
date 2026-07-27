#include "pch.h"
#include "AssetImporter.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>

#include <filesystem>
#include <algorithm>
#include <iostream>
#include <limits>
#include <sstream>
#include <unordered_set>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include "../ProjectContext.h"

namespace
{
    ma_engine gAudioEngine;
    bool gAudioInitialized = false;
    std::string gLastError;
    std::vector<std::string> gDiagnostics;
    const std::unordered_set<std::string> kModelExtensions = {
        ".obj", ".fbx", ".gltf", ".glb", ".dae", ".3ds", ".blend", ".ply", ".stl"
    };
    const std::unordered_set<std::string> kTextureExtensions = {
        ".png", ".jpg", ".jpeg", ".bmp", ".tga", ".hdr", ".psd"
    };
    const std::unordered_set<std::string> kAudioExtensions = {
        ".wav", ".mp3", ".ogg", ".flac"
    };

    void AddDiagnostic(const std::string& message)
    {
        gDiagnostics.push_back(message);
        if (gDiagnostics.size() > 64)
        {
            gDiagnostics.erase(gDiagnostics.begin(), gDiagnostics.begin() + static_cast<std::ptrdiff_t>(gDiagnostics.size() - 64));
        }
    }

    void SetLastError(const std::string& message)
    {
        gLastError = message;
        AddDiagnostic(message);
        std::cerr << message << "\n";
    }

    std::string ToLowerExtension(const std::filesystem::path& path)
    {
        std::string extension = path.extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(), ::tolower);
        return extension;
    }

    bool ValidateExtension(
        const std::filesystem::path& path,
        const std::unordered_set<std::string>& supportedExtensions,
        const char* assetKind)
    {
        const std::string extension = ToLowerExtension(path);
        if (supportedExtensions.find(extension) != supportedExtensions.end())
        {
            return true;
        }

        SetLastError(std::string("[AssetImporter] Unsupported ") + assetKind +
            " format: " + path.filename().string());
        return false;
    }

    std::string NormalizeProjectRelativePath(const std::filesystem::path& path)
    {
        return ProjectContext::ToProjectRelativeString(path);
    }

    std::filesystem::path ResolveAssetPath(const std::string& path)
    {
        return ProjectContext::ResolveAssetPath(std::filesystem::path(path));
    }

    std::filesystem::path GetImportTargetFolder(const char* folderName)
    {
        return ProjectContext::GetAssetRoot() / folderName;
    }

    glm::vec3 TransformAssimpPosition(const aiMatrix4x4& transform, const aiVector3D& position)
    {
        return {
            transform.a1 * position.x + transform.a2 * position.y + transform.a3 * position.z + transform.a4,
            transform.b1 * position.x + transform.b2 * position.y + transform.b3 * position.z + transform.b4,
            transform.c1 * position.x + transform.c2 * position.y + transform.c3 * position.z + transform.c4
        };
    }

    glm::vec3 TransformAssimpNormal(const aiMatrix4x4& transform, const aiVector3D& normal)
    {
        glm::vec3 value{
            transform.a1 * normal.x + transform.a2 * normal.y + transform.a3 * normal.z,
            transform.b1 * normal.x + transform.b2 * normal.y + transform.b3 * normal.z,
            transform.c1 * normal.x + transform.c2 * normal.y + transform.c3 * normal.z
        };
        return glm::length(value) > 0.0001f ? glm::normalize(value) : glm::vec3{ 0.0f, 1.0f, 0.0f };
    }

    glm::mat4 ToGlmMatrix(const aiMatrix4x4& value)
    {
        glm::mat4 result(1.0f);
        result[0][0] = value.a1; result[1][0] = value.a2; result[2][0] = value.a3; result[3][0] = value.a4;
        result[0][1] = value.b1; result[1][1] = value.b2; result[2][1] = value.b3; result[3][1] = value.b4;
        result[0][2] = value.c1; result[1][2] = value.c2; result[2][2] = value.c3; result[3][2] = value.c4;
        result[0][3] = value.d1; result[1][3] = value.d2; result[2][3] = value.d3; result[3][3] = value.d4;
        return result;
    }

    Mat4 ToEngineMatrix(const aiMatrix4x4& value)
    {
        const glm::mat4 source = ToGlmMatrix(value); Mat4 result{};
        for (int column = 0; column < 4; ++column) for (int row = 0; row < 4; ++row) result.m[column * 4 + row] = source[column][row];
        return result;
    }

    bool AppendAssimpMesh(
        const aiMesh& sourceMesh,
        const aiMatrix4x4& nodeTransform,
        MeshData& mesh,
        std::size_t& invalidVertexCount,
        std::size_t& invalidFaceCount)
    {
        if (!sourceMesh.HasPositions() || sourceMesh.mNumVertices == 0)
        {
            return false;
        }

        const std::uint32_t baseVertex = static_cast<std::uint32_t>(mesh.vertices.size());
        const std::uint32_t baseIndex = static_cast<std::uint32_t>(mesh.indices.size());
        mesh.vertices.reserve(mesh.vertices.size() + sourceMesh.mNumVertices);
        mesh.indices.reserve(mesh.indices.size() + sourceMesh.mNumFaces * 3);

        std::vector<std::uint32_t> vertexRemap(
            sourceMesh.mNumVertices,
            (std::numeric_limits<std::uint32_t>::max)());

        for (unsigned int i = 0; i < sourceMesh.mNumVertices; ++i)
        {
            const aiVector3D& sourcePosition = sourceMesh.mVertices[i];
            if (!std::isfinite(sourcePosition.x) ||
                !std::isfinite(sourcePosition.y) ||
                !std::isfinite(sourcePosition.z))
            {
                ++invalidVertexCount;
                continue;
            }

            Vertex vertex{};
            vertex.position = TransformAssimpPosition(nodeTransform, sourcePosition);

            if (sourceMesh.HasNormals())
            {
                const aiVector3D& sourceNormal = sourceMesh.mNormals[i];
                vertex.normal = TransformAssimpNormal(nodeTransform, {
                    std::isfinite(sourceNormal.x) ? sourceNormal.x : 0.0f,
                    std::isfinite(sourceNormal.y) ? sourceNormal.y : 1.0f,
                    std::isfinite(sourceNormal.z) ? sourceNormal.z : 0.0f
                    });
            }

            if (sourceMesh.HasTextureCoords(0))
            {
                const aiVector3D& uv = sourceMesh.mTextureCoords[0][i];
                vertex.uv = {
                    std::isfinite(uv.x) ? uv.x : 0.0f,
                    std::isfinite(uv.y) ? uv.y : 0.0f
                };
            }

            mesh.vertices.push_back(vertex);
            vertexRemap[i] = static_cast<std::uint32_t>(mesh.vertices.size() - baseVertex - 1);
        }

        for (unsigned int boneSourceIndex = 0; boneSourceIndex < sourceMesh.mNumBones; ++boneSourceIndex)
        {
            const aiBone* sourceBone = sourceMesh.mBones[boneSourceIndex];
            if (sourceBone == nullptr) continue;
            const std::string boneName = sourceBone->mName.C_Str();
            auto boneIt = std::find(mesh.boneNames.begin(), mesh.boneNames.end(), boneName);
            std::size_t boneIndex = static_cast<std::size_t>(std::distance(mesh.boneNames.begin(), boneIt));
            if (boneIt == mesh.boneNames.end())
            {
                if (mesh.boneNames.size() >= 64) continue;
                boneIndex = mesh.boneNames.size();
                mesh.boneNames.push_back(boneName);
                mesh.inverseBindPoses.push_back(ToGlmMatrix(sourceBone->mOffsetMatrix));
            }

            for (unsigned int weightIndex = 0; weightIndex < sourceBone->mNumWeights; ++weightIndex)
            {
                const aiVertexWeight& sourceWeight = sourceBone->mWeights[weightIndex];
                if (static_cast<std::size_t>(sourceWeight.mVertexId) >= vertexRemap.size() || sourceWeight.mWeight <= 0.0f) continue;
                const std::uint32_t remapped = vertexRemap[sourceWeight.mVertexId];
                if (remapped == (std::numeric_limits<std::uint32_t>::max)()) continue;
                Vertex& vertex = mesh.vertices[baseVertex + remapped];
                for (int slot = 0; slot < 4; ++slot)
                {
                    if (vertex.boneIndices[slot] < 0)
                    {
                        vertex.boneIndices[slot] = static_cast<int>(boneIndex);
                        vertex.boneWeights[slot] = sourceWeight.mWeight;
                        break;
                    }
                }
            }
        }

        for (std::size_t vertexIndex = baseVertex; vertexIndex < mesh.vertices.size(); ++vertexIndex)
        {
            Vertex& vertex = mesh.vertices[vertexIndex];
            const float weightSum = vertex.boneWeights.x + vertex.boneWeights.y + vertex.boneWeights.z + vertex.boneWeights.w;
            if (weightSum > 0.00001f) vertex.boneWeights /= weightSum;
        }

        for (unsigned int i = 0; i < sourceMesh.mNumFaces; ++i)
        {
            const aiFace& face = sourceMesh.mFaces[i];
            if (face.mNumIndices != 3)
            {
                continue;
            }

            bool validFace = true;
            for (unsigned int j = 0; j < face.mNumIndices; ++j)
            {
                if (face.mIndices[j] >= sourceMesh.mNumVertices ||
                    vertexRemap[face.mIndices[j]] == (std::numeric_limits<std::uint32_t>::max)())
                {
                    validFace = false;
                    break;
                }
            }

            if (!validFace)
            {
                ++invalidFaceCount;
                continue;
            }

            for (unsigned int j = 0; j < face.mNumIndices; ++j)
            {
                mesh.indices.push_back(baseVertex + vertexRemap[face.mIndices[j]]);
            }
        }

        const std::uint32_t indexCount = static_cast<std::uint32_t>(mesh.indices.size()) - baseIndex;
        if (indexCount == 0)
        {
            return false;
        }

        MeshData::SubMesh subMesh;
        subMesh.indexOffset = baseIndex;
        subMesh.indexCount = indexCount;
        subMesh.materialIndex = sourceMesh.mMaterialIndex;
        subMesh.name = sourceMesh.mName.C_Str();
        mesh.subMeshes.push_back(subMesh);
        return true;
    }

    bool CopyIntoProject(const std::filesystem::path& source, const std::filesystem::path& targetFolder)
    {
        std::error_code ec;
        std::filesystem::create_directories(targetFolder, ec);
        if (ec)
        {
            SetLastError("[AssetImporter] Failed to create folder: " + targetFolder.string());
            return false;
        }

        const auto destination = targetFolder / source.filename();
        std::filesystem::copy_file(source, destination, std::filesystem::copy_options::overwrite_existing, ec);
        if (ec)
        {
            SetLastError("[AssetImporter] Copy failed: " + ec.message());
            return false;
        }

        return true;
    }

    void InitAudio()
    {
        if (!gAudioInitialized)
        {
            if (ma_engine_init(nullptr, &gAudioEngine) == MA_SUCCESS)
            {
                gAudioInitialized = true;
                std::cout << "[Audio] MiniAudio initialized.\n";
            }
            else
            {
                std::cerr << "[Audio] Failed to initialize MiniAudio engine.\n";
            }
        }
    }

    void ShutdownAudio()
    {
        if (gAudioInitialized)
        {
            ma_engine_uninit(&gAudioEngine);
            gAudioInitialized = false;
            std::cout << "[Audio] MiniAudio shut down.\n";
        }
    }
}

MeshData AssetImporter::ImportModel(const std::string& path)
{
    ClearLastError();
    MeshData mesh;
    Assimp::Importer importer;
    const std::filesystem::path resolvedPath = ResolveAssetPath(path);

    const aiScene* scene = importer.ReadFile(resolvedPath.string(),
        aiProcess_Triangulate |
        aiProcess_JoinIdenticalVertices |
        aiProcess_SortByPType |
        aiProcess_GenNormals |
        aiProcess_ImproveCacheLocality |
        aiProcess_FindInvalidData |
        aiProcess_ValidateDataStructure |
        aiProcess_FlipUVs);

    if (scene == nullptr || !scene->HasMeshes())
    {
        const std::string assimpError = importer.GetErrorString();
        SetLastError("[ModelImporter] Failed to load: " + resolvedPath.string() +
            (assimpError.empty() ? std::string{} : " (" + assimpError + ")"));
        return mesh;
    }

    std::size_t importedMeshCount = 0;
    std::size_t skippedMeshCount = 0;
    std::size_t invalidVertexCount = 0;
    std::size_t invalidFaceCount = 0;
    std::size_t skeletalMeshCount = 0;
    std::size_t boneCount = 0;
    std::unordered_set<unsigned int> visitedMeshIndices;

    const auto importNode = [&](const auto& self, const aiNode* node, const aiMatrix4x4& parentTransform) -> void
        {
            if (node == nullptr)
            {
                return;
            }

            const aiMatrix4x4 nodeTransform = parentTransform * node->mTransformation;
            for (unsigned int i = 0; i < node->mNumMeshes; ++i)
            {
                const unsigned int meshIndex = node->mMeshes[i];
                if (meshIndex >= scene->mNumMeshes)
                {
                    ++skippedMeshCount;
                    continue;
                }

                const aiMesh* sourceMesh = scene->mMeshes[meshIndex];
                if (sourceMesh == nullptr)
                {
                    ++skippedMeshCount;
                    continue;
                }

                visitedMeshIndices.insert(meshIndex);
                if (sourceMesh->HasBones())
                {
                    ++skeletalMeshCount;
                    boneCount += sourceMesh->mNumBones;
                }
                if (AppendAssimpMesh(*sourceMesh, nodeTransform, mesh, invalidVertexCount, invalidFaceCount))
                {
                    ++importedMeshCount;
                }
                else
                {
                    ++skippedMeshCount;
                }
            }

            for (unsigned int i = 0; i < node->mNumChildren; ++i)
            {
                self(self, node->mChildren[i], nodeTransform);
            }
        };

    importNode(importNode, scene->mRootNode, aiMatrix4x4{});

    for (unsigned int meshIndex = 0; meshIndex < scene->mNumMeshes; ++meshIndex)
    {
        if (visitedMeshIndices.find(meshIndex) != visitedMeshIndices.end())
        {
            continue;
        }

        const aiMesh* sourceMesh = scene->mMeshes[meshIndex];
        if (sourceMesh == nullptr)
        {
            ++skippedMeshCount;
            continue;
        }

        if (sourceMesh->HasBones())
        {
            ++skeletalMeshCount;
            boneCount += sourceMesh->mNumBones;
        }
        if (AppendAssimpMesh(*sourceMesh, aiMatrix4x4{}, mesh, invalidVertexCount, invalidFaceCount))
        {
            ++importedMeshCount;
        }
        else
        {
            ++skippedMeshCount;
        }
    }

    if (!mesh.IsValid())
    {
        std::ostringstream error;
        error << "[ModelImporter] No valid mesh data found: " << resolvedPath.string();
        if (invalidVertexCount > 0 || invalidFaceCount > 0)
        {
            error << " (invalid vertices: " << invalidVertexCount
                << ", invalid faces: " << invalidFaceCount << ")";
        }
        SetLastError(error.str());
        return {};
    }

    std::cout << "[ModelImporter] Loaded "
        << mesh.vertices.size()
        << " vertices, "
        << mesh.indices.size() / 3
        << " triangles across "
        << importedMeshCount
        << " mesh(es), "
        << scene->mNumMaterials
        << " material slot(s) from "
        << NormalizeProjectRelativePath(resolvedPath)
        << "\n";
    AddDiagnostic("[ModelImporter] Loaded " + NormalizeProjectRelativePath(resolvedPath));

    if (skeletalMeshCount > 0 || scene->mNumAnimations > 0)
    {
        std::ostringstream animationDiagnostic;
        animationDiagnostic << "[ModelImporter] Skeletal data detected in "
            << NormalizeProjectRelativePath(resolvedPath)
            << ": " << skeletalMeshCount << " skinned mesh(es), "
            << boneCount << " bone(s), "
            << scene->mNumAnimations << " animation clip(s). "
            << "Bone weights and inverse-bind metadata were imported for the GPU skinning path; animation clips are exposed through AnimationComponent playback.";
        AddDiagnostic(animationDiagnostic.str());
        std::cout << animationDiagnostic.str() << "\n";
    }

    if (skippedMeshCount > 0 || invalidVertexCount > 0 || invalidFaceCount > 0)
    {
        std::cout << "[ModelImporter] Skipped "
            << skippedMeshCount
            << " mesh(es), "
            << invalidVertexCount
            << " invalid vertices, "
            << invalidFaceCount
            << " invalid faces.\n";
    }

    return mesh;
}

std::vector<TransformAnimationClip> AssetImporter::ImportAnimationClips(const std::string& path)
{
    std::vector<TransformAnimationClip> clips;
    const std::filesystem::path resolvedPath = ResolveAssetPath(path);
    Assimp::Importer importer;
    const aiScene* scene = importer.ReadFile(resolvedPath.string(), aiProcess_ValidateDataStructure);
    if (scene == nullptr || !scene->HasAnimations())
    {
        SetLastError("[AnimationImporter] No animation clips found: " + resolvedPath.string());
        return clips;
    }
    for (unsigned int animationIndex = 0; animationIndex < scene->mNumAnimations; ++animationIndex)
    {
        const aiAnimation* source = scene->mAnimations[animationIndex];
        if (source == nullptr) continue;
        const double ticksPerSecond = source->mTicksPerSecond > 0.0 ? source->mTicksPerSecond : 25.0;
        TransformAnimationClip clip;
        clip.name = source->mName.length > 0 ? source->mName.C_Str() : "Clip" + std::to_string(animationIndex + 1);
        clip.duration = static_cast<float>(source->mDuration / ticksPerSecond);
        const aiNodeAnim* channel = nullptr;
        if (scene->mRootNode != nullptr)
        {
            for (unsigned int channelIndex = 0; channelIndex < source->mNumChannels; ++channelIndex)
                if (source->mChannels[channelIndex] != nullptr && source->mChannels[channelIndex]->mNodeName == scene->mRootNode->mName)
                { channel = source->mChannels[channelIndex]; break; }
        }
        if (channel == nullptr && source->mNumChannels > 0) channel = source->mChannels[0];
        if (channel != nullptr)
        {
            clip.positionKeys.reserve(channel->mNumPositionKeys);
            for (unsigned int keyIndex = 0; keyIndex < channel->mNumPositionKeys; ++keyIndex)
            {
                const auto& key = channel->mPositionKeys[keyIndex];
                clip.positionKeys.push_back({static_cast<float>(key.mTime / ticksPerSecond), {key.mValue.x, key.mValue.y, key.mValue.z}});
            }
            clip.rotationKeys.reserve(channel->mNumRotationKeys);
            for (unsigned int keyIndex = 0; keyIndex < channel->mNumRotationKeys; ++keyIndex)
            {
                const auto& key = channel->mRotationKeys[keyIndex];
                const glm::vec3 euler = glm::eulerAngles(glm::quat(key.mValue.w, key.mValue.x, key.mValue.y, key.mValue.z));
                clip.rotationKeys.push_back({static_cast<float>(key.mTime / ticksPerSecond), {euler.x, euler.y, euler.z}});
            }
            clip.scaleKeys.reserve(channel->mNumScalingKeys);
            for (unsigned int keyIndex = 0; keyIndex < channel->mNumScalingKeys; ++keyIndex)
            {
                const auto& key = channel->mScalingKeys[keyIndex];
                clip.scaleKeys.push_back({static_cast<float>(key.mTime / ticksPerSecond), {key.mValue.x, key.mValue.y, key.mValue.z}});
            }
        }
        clips.push_back(std::move(clip));
    }
    AddDiagnostic("[AnimationImporter] Imported " + std::to_string(clips.size()) + " clip(s) from " + NormalizeProjectRelativePath(resolvedPath));
    return clips;
}

bool AssetImporter::ImportSkeletalAnimation(const std::string& path, std::vector<SkeletonBone>& skeleton, std::vector<SkeletalAnimationClip>& clips)
{
    skeleton.clear(); clips.clear(); const std::filesystem::path resolvedPath=ResolveAssetPath(path); Assimp::Importer importer;
    const aiScene* scene=importer.ReadFile(resolvedPath.string(),aiProcess_ValidateDataStructure);
    if(scene==nullptr||scene->mRootNode==nullptr){SetLastError("[AnimationImporter] Could not load skeleton: "+resolvedPath.string());return false;}
    std::unordered_map<std::string,int> boneIndices;
    const auto addMesh=[&](const aiMesh* mesh)
    {
        if(mesh==nullptr)return;for(unsigned int index=0;index<mesh->mNumBones;++index)
        {
            const aiBone* source=mesh->mBones[index];if(source==nullptr)continue;const std::string name=source->mName.C_Str();
            if(boneIndices.contains(name))continue;const int boneIndex=static_cast<int>(skeleton.size());boneIndices[name]=boneIndex;
            SkeletonBone bone;bone.name=name;bone.inverseBindPose=ToEngineMatrix(source->mOffsetMatrix);skeleton.push_back(std::move(bone));
        }
    };
    std::unordered_set<unsigned int> visited;
    const auto visit=[&](const auto& self,const aiNode* node)->void
    {
        if(node==nullptr)return;for(unsigned int index=0;index<node->mNumMeshes;++index)if(node->mMeshes[index]<scene->mNumMeshes){visited.insert(node->mMeshes[index]);addMesh(scene->mMeshes[node->mMeshes[index]]);}
        for(unsigned int index=0;index<node->mNumChildren;++index)self(self,node->mChildren[index]);
    };
    visit(visit,scene->mRootNode);for(unsigned int index=0;index<scene->mNumMeshes;++index)if(!visited.contains(index))addMesh(scene->mMeshes[index]);
    for(auto& bone:skeleton)
    {
        const aiNode* node=scene->mRootNode->FindNode(aiString(bone.name));if(node==nullptr)continue;bone.bindLocalPose=ToEngineMatrix(node->mTransformation);
        for(const aiNode* parent=node->mParent;parent!=nullptr;parent=parent->mParent)
        {const auto found=boneIndices.find(parent->mName.C_Str());if(found!=boneIndices.end()){bone.parentIndex=found->second;break;}}
    }
    for(unsigned int animationIndex=0;animationIndex<scene->mNumAnimations;++animationIndex)
    {
        const aiAnimation* source=scene->mAnimations[animationIndex];if(source==nullptr)continue;const double ticks=source->mTicksPerSecond>0.0?source->mTicksPerSecond:25.0;
        SkeletalAnimationClip clip;clip.name=source->mName.length>0?source->mName.C_Str():"Clip"+std::to_string(animationIndex+1);clip.duration=static_cast<float>(source->mDuration/ticks);
        for(unsigned int channelIndex=0;channelIndex<source->mNumChannels;++channelIndex)
        {
            const aiNodeAnim* channel=source->mChannels[channelIndex];if(channel==nullptr||!boneIndices.contains(channel->mNodeName.C_Str()))continue;SkeletalBoneTrack track;track.boneName=channel->mNodeName.C_Str();
            for(unsigned int keyIndex=0;keyIndex<channel->mNumPositionKeys;++keyIndex){const auto& key=channel->mPositionKeys[keyIndex];track.positionKeys.push_back({static_cast<float>(key.mTime/ticks),{key.mValue.x,key.mValue.y,key.mValue.z}});}
            for(unsigned int keyIndex=0;keyIndex<channel->mNumRotationKeys;++keyIndex){const auto& key=channel->mRotationKeys[keyIndex];track.rotationKeys.push_back({static_cast<float>(key.mTime/ticks),glm::quat(key.mValue.w,key.mValue.x,key.mValue.y,key.mValue.z)});}
            for(unsigned int keyIndex=0;keyIndex<channel->mNumScalingKeys;++keyIndex){const auto& key=channel->mScalingKeys[keyIndex];track.scaleKeys.push_back({static_cast<float>(key.mTime/ticks),{key.mValue.x,key.mValue.y,key.mValue.z}});}
            clip.tracks.push_back(std::move(track));
        }
        clips.push_back(std::move(clip));
    }
    if(skeleton.empty()){SetLastError("[AnimationImporter] Model has no deform bones: "+resolvedPath.string());return false;}
    AddDiagnostic("[AnimationImporter] Imported "+std::to_string(skeleton.size())+" bones and "+std::to_string(clips.size())+" skeletal clip(s)");return true;
}

bool AssetImporter::ImportModelAsset(const std::string& path)
{
    ClearLastError();
    const std::filesystem::path source = ResolveAssetPath(path);
    if (!std::filesystem::exists(source))
    {
        SetLastError("[AssetImporter] Model source file not found: " + path);
        return false;
    }
    if (!ValidateExtension(source, kModelExtensions, "model"))
    {
        return false;
    }

    const MeshData mesh = ImportModel(path);
    if (!mesh.IsValid())
    {
        return false;
    }

    if (!CopyIntoProject(source, GetImportTargetFolder("Models")))
    {
        return false;
    }

    std::cout << "[AssetImporter] Imported model to "
        << NormalizeProjectRelativePath(GetImportTargetFolder("Models") / source.filename())
        << "\n";
    AddDiagnostic("[AssetImporter] Imported model to " +
        NormalizeProjectRelativePath(GetImportTargetFolder("Models") / source.filename()));
    return true;
}

ImportedTexture AssetImporter::LoadTextureData(const std::string& path, const bool flipVertically)
{
    ClearLastError();
    ImportedTexture texture;
    stbi_set_flip_vertically_on_load(flipVertically ? 1 : 0);

    const std::filesystem::path resolvedPath = ResolveAssetPath(path);
    if (!std::filesystem::exists(resolvedPath))
    {
        SetLastError("[TextureImporter] Texture source file not found: " + resolvedPath.string());
        return texture;
    }
    if (!ValidateExtension(resolvedPath, kTextureExtensions, "texture"))
    {
        return texture;
    }
    unsigned char* pixels = stbi_load(resolvedPath.string().c_str(), &texture.width, &texture.height, &texture.channels, 0);
    if (pixels == nullptr)
    {
        SetLastError("[TextureImporter] Failed to load: " + resolvedPath.string());
        return texture;
    }
    if (texture.channels < 1 || texture.channels > 4)
    {
        stbi_image_free(pixels);
        SetLastError("[TextureImporter] Unsupported channel layout in: " + resolvedPath.string());
        return {};
    }

    const std::size_t byteCount = static_cast<std::size_t>(texture.width) *
        static_cast<std::size_t>(texture.height) *
        static_cast<std::size_t>(texture.channels);

    texture.pixels.assign(pixels, pixels + byteCount);
    stbi_image_free(pixels);
    return texture;
}

void AssetImporter::ImportTexture(const std::string& path)
{
    const ImportedTexture texture = LoadTextureData(path, true);
    if (!texture.IsValid())
    {
        return;
    }

    std::cout << "[TextureImporter] Loaded " << path << " ("
        << texture.width << "x" << texture.height << ", "
        << texture.channels << " channels)\n";
    AddDiagnostic("[TextureImporter] Loaded " + NormalizeProjectRelativePath(ResolveAssetPath(path)));

    const std::filesystem::path src = ResolveAssetPath(path);
    if (CopyIntoProject(src, GetImportTargetFolder("Textures")))
    {
        std::cout << "[AssetImporter] Imported to "
            << NormalizeProjectRelativePath(GetImportTargetFolder("Textures") / src.filename())
            << "\n";
        AddDiagnostic("[AssetImporter] Imported texture to " +
            NormalizeProjectRelativePath(GetImportTargetFolder("Textures") / src.filename()));
    }
}

void AssetImporter::ImportAudio(const std::string& path)
{
    ClearLastError();
    const std::filesystem::path source = ResolveAssetPath(path);
    if (!std::filesystem::exists(source))
    {
        SetLastError("[AudioImporter] Audio source file not found: " + path);
        return;
    }
    if (!ValidateExtension(source, kAudioExtensions, "audio"))
    {
        return;
    }
    if (!EnsureAudioEngine())
    {
        SetLastError("[AudioImporter] Cannot play audio - engine not initialized.");
        return;
    }

    ma_sound previewSound{};
    const ma_result initResult = ma_sound_init_from_file(
        &gAudioEngine,
        source.string().c_str(),
        MA_SOUND_FLAG_DECODE,
        nullptr,
        nullptr,
        &previewSound);
    if (initResult != MA_SUCCESS)
    {
        SetLastError("[AudioImporter] Failed to decode sound: " + source.string());
        return;
    }
    ma_sound_uninit(&previewSound);

    if (!CopyIntoProject(source, GetImportTargetFolder("Audio")))
    {
        return;
    }

    const ma_result result = ma_engine_play_sound(&gAudioEngine, source.string().c_str(), nullptr);
    if (result != MA_SUCCESS)
    {
        SetLastError("[AudioImporter] Failed to play sound: " + source.string());
    }
    else
    {
        std::cout << "[AudioImporter] Playing: " << NormalizeProjectRelativePath(source) << "\n";
        AddDiagnostic("[AudioImporter] Imported audio " +
            NormalizeProjectRelativePath(GetImportTargetFolder("Audio") / source.filename()));
    }
}

bool AssetImporter::EnsureAudioEngine()
{
    InitAudio();
    return gAudioInitialized;
}

ma_engine* AssetImporter::GetAudioEngine()
{
    return gAudioInitialized ? &gAudioEngine : nullptr;
}

const std::string& AssetImporter::GetLastError()
{
    return gLastError;
}

const std::vector<std::string>& AssetImporter::GetDiagnostics()
{
    return gDiagnostics;
}

void AssetImporter::ClearDiagnostics()
{
    gDiagnostics.clear();
}

void AssetImporter::ClearLastError()
{
    gLastError.clear();
}

void AssetImporter::Shutdown()
{
    ShutdownAudio();
}
