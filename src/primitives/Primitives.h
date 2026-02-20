#pragma once 

#include <filament/Engine.h>
#include <filament/Scene.h>
#include <filament/Box.h>
#include <utils/EntityManager.h>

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
            static utils::Entity createCube(Engine* engine, Scene* scene);
            static utils::Entity createTriangle(Engine* engine, Scene* scene);  // Test function
            static void cleanup(Engine* engine);

        private:
            static Material* getDefaultMaterial(Engine* engine);
            static VertexBuffer* createVertexBuffer(Engine* engine, const float* vertices, const VertexLayout& layout);
            static IndexBuffer* createIndexBuffer(Engine* engine, const uint16_t* indices, size_t indexCount);
            static utils::Entity createRenderable(Engine* engine, Scene* scene, VertexBuffer* vertexBuffer, IndexBuffer* indexBuffer, uint32_t indexCount, const Box& boundingBox);
    };
}