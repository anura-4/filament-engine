#pragma once 

#include <filament/Engine.h>
#include <filament/Scene.h>
#include <filament/Box.h>

#include <utils/EntityManager.h>

#include <gltfio/MaterialProvider.h>
#include <gltfio/materials/uberarchive.h>

using namespace filament::gltfio;


namespace filament
{
    class Material;
    class VertexBuffer;
    class IndexBuffer;

    struct VertexLayout 
    {
        uint32_t vertexCount;
        uint32_t stride;
    };

    class Primitives
    {
        public:
            static utils::Entity createCube(
                Engine* engine, 
                Scene* scene, 
                filament::math::float3 position = {0.0f, 0.0f, 0.0f},
                filament::math::float3 scale = {1.0f, 1.0f, 1.0f});
            static utils::Entity createTriangle(Engine* engine, Scene* scene);  // Test function
            static void cleanup(Engine* engine);

        private:
            static MaterialProvider* getMaterialProvider(Engine* engine);
            static MaterialInstance* getSharedMaterialInstance(Engine* engine);
            static VertexBuffer* createVertexBuffer(Engine* engine, const float* vertices, const VertexLayout& layout);
            static IndexBuffer* createIndexBuffer(Engine* engine, const uint16_t* indices, size_t indexCount);

            static MaterialProvider* sProvider;
            static MaterialInstance* sSharedMI;
    };
}