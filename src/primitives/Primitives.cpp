#include "Primitives.h"

#include <filament/Material.h>
#include <filament/MaterialInstance.h>
#include <filament/RenderableManager.h>
#include <filament/VertexBuffer.h>
#include <filament/IndexBuffer.h>
#include <filament/Color.h>
#include <filament/TransformManager.h>

#include <iostream>

namespace filament
{
    // Static member initialization
    MaterialProvider* Primitives::sProvider = nullptr;
    MaterialInstance* Primitives::sSharedMI = nullptr;

    MaterialProvider *Primitives::getMaterialProvider(Engine *engine)
    {
        if (!sProvider) {
            sProvider = createUbershaderProvider(
                engine, UBERARCHIVE_DEFAULT_DATA, UBERARCHIVE_DEFAULT_SIZE);
        }
        return sProvider;
    }

    MaterialInstance *Primitives::getSharedMaterialInstance(Engine *engine)
    {
        if (!sSharedMI) {
            MaterialProvider *provider = getMaterialProvider(engine);
            MaterialKey key = {};
            key.alphaMode = AlphaMode::OPAQUE;

            UvMap uvmap;
            sSharedMI = provider->createMaterialInstance(&key, &uvmap, "shared_cube");

            sSharedMI->setParameter("baseColorFactor", math::float4{0.8f, 0.2f, 0.1f, 1.0f});
            sSharedMI->setParameter("metallicFactor", 0.0f);
            sSharedMI->setParameter("roughnessFactor", 0.8f);
            sSharedMI->setParameter("emissiveFactor", math::float3{0.0f});
        }
        return sSharedMI;
    }

    void Primitives::cleanup(Engine *engine)
    {
        sSharedMI = nullptr; // Owned by provider, cleaned up with it
        if (sProvider) {
            delete sProvider;
            sProvider = nullptr;
        }
    }

    VertexBuffer *Primitives::createVertexBuffer(Engine *engine, const float *vertices, const VertexLayout &layout)
    {
        size_t bufferSize = layout.vertexCount * layout.stride;
        std::cout << "DEBUG VB: vertexCount=" << layout.vertexCount << ", stride=" << layout.stride << ", bufferSize=" << bufferSize << std::endl;
        VertexBuffer::BufferDescriptor vertexBufferDescriptor(vertices, bufferSize);
        VertexBuffer *vertexBuffer = VertexBuffer::Builder()
                                         .vertexCount(layout.vertexCount)
                                         .bufferCount(1)
                                         .attribute(VertexAttribute::POSITION, 0, VertexBuffer::AttributeType::FLOAT3, 0, layout.stride)
                                         .build(*engine);
        std::cout << "DEBUG VB: Built vertex buffer" << std::endl;
        vertexBuffer->setBufferAt(*engine, 0, std::move(vertexBufferDescriptor));
        std::cout << "DEBUG VB: Set buffer data" << std::endl;
        return vertexBuffer;
    }

    IndexBuffer *Primitives::createIndexBuffer(Engine *engine, const uint16_t *indices, size_t indexCount)
    {
        size_t bufferSize = indexCount * sizeof(uint16_t);
        std::cout << "DEBUG IB: indexCount=" << indexCount << ", bufferSize=" << bufferSize << std::endl;
        IndexBuffer::BufferDescriptor indexBufferDescriptor(indices, bufferSize);
        IndexBuffer *indexBuffer = IndexBuffer::Builder()
                                       .indexCount(indexCount)
                                       .build(*engine);
        std::cout << "DEBUG IB: Built index buffer" << std::endl;
        indexBuffer->setBuffer(*engine, std::move(indexBufferDescriptor));
        std::cout << "DEBUG IB: Set buffer data" << std::endl;
        return indexBuffer;
    }

    utils::Entity Primitives::createCube(
        Engine *engine,
        Scene *scene,
        filament::math::float3 position,
        filament::math::float3 scale)
    {
        // Clean cube vertices - 24 vertices (4 per face), each with x,y,z
        static float vertices[] = {
            // Front face (z = 1)
            -1.0f,
            -1.0f,
            1.0f, // 0: bottom-left
            1.0f,
            -1.0f,
            1.0f, // 1: bottom-right
            1.0f,
            1.0f,
            1.0f, // 2: top-right
            -1.0f,
            1.0f,
            1.0f, // 3: top-left

            // Back face (z = -1)
            -1.0f,
            -1.0f,
            -1.0f, // 4: bottom-left
            -1.0f,
            1.0f,
            -1.0f, // 5: top-left
            1.0f,
            1.0f,
            -1.0f, // 6: top-right
            1.0f,
            -1.0f,
            -1.0f, // 7: bottom-right

            // Top face (y = 1)
            -1.0f,
            1.0f,
            -1.0f, // 8
            -1.0f,
            1.0f,
            1.0f, // 9
            1.0f,
            1.0f,
            1.0f, // 10
            1.0f,
            1.0f,
            -1.0f, // 11

            // Bottom face (y = -1)
            -1.0f,
            -1.0f,
            -1.0f, // 12
            1.0f,
            -1.0f,
            -1.0f, // 13
            1.0f,
            -1.0f,
            1.0f, // 14
            -1.0f,
            -1.0f,
            1.0f, // 15

            // Right face (x = 1)
            1.0f,
            -1.0f,
            -1.0f, // 16
            1.0f,
            1.0f,
            -1.0f, // 17
            1.0f,
            1.0f,
            1.0f, // 18
            1.0f,
            -1.0f,
            1.0f, // 19

            // Left face (x = -1)
            -1.0f,
            -1.0f,
            -1.0f, // 20
            -1.0f,
            -1.0f,
            1.0f, // 21
            -1.0f,
            1.0f,
            1.0f, // 22
            -1.0f,
            1.0f,
            -1.0f, // 23
        };

        // Vertex colors (24 vertices, UBYTE4 white - actual color via baseColorFactor)
        static const uint8_t colors[24 * 4] = {
            // Front face
            255,255,255,255, 255,255,255,255, 255,255,255,255, 255,255,255,255,
            // Back face
            255,255,255,255, 255,255,255,255, 255,255,255,255, 255,255,255,255,
            // Top face
            255,255,255,255, 255,255,255,255, 255,255,255,255, 255,255,255,255,
            // Bottom face
            255,255,255,255, 255,255,255,255, 255,255,255,255, 255,255,255,255,
            // Right face
            255,255,255,255, 255,255,255,255, 255,255,255,255, 255,255,255,255,
            // Left face
            255,255,255,255, 255,255,255,255, 255,255,255,255, 255,255,255,255,
        };

        // Tangents (24 vertices - one per face corner)
        static const filament::math::quatf tangents[] = {
            // Front face (normal = +Z)
            {0.0f, 0.0f, 0.0f, 1.0f},
            {0.0f, 0.0f, 0.0f, 1.0f},
            {0.0f, 0.0f, 0.0f, 1.0f},
            {0.0f, 0.0f, 0.0f, 1.0f},
            // Back face (normal = -Z)
            {0.0f, 1.0f, 0.0f, 0.0f},
            {0.0f, 1.0f, 0.0f, 0.0f},
            {0.0f, 1.0f, 0.0f, 0.0f},
            {0.0f, 1.0f, 0.0f, 0.0f},
            // Top face (normal = +Y)
            {-0.707f, 0.0f, 0.0f, 0.707f},
            {-0.707f, 0.0f, 0.0f, 0.707f},
            {-0.707f, 0.0f, 0.0f, 0.707f},
            {-0.707f, 0.0f, 0.0f, 0.707f},
            // Bottom face (normal = -Y)
            {0.707f, 0.0f, 0.0f, 0.707f},
            {0.707f, 0.0f, 0.0f, 0.707f},
            {0.707f, 0.0f, 0.0f, 0.707f},
            {0.707f, 0.0f, 0.0f, 0.707f},
            // Right face (normal = +X)
            {0.0f, 0.707f, 0.0f, 0.707f},
            {0.0f, 0.707f, 0.0f, 0.707f},
            {0.0f, 0.707f, 0.0f, 0.707f},
            {0.0f, 0.707f, 0.0f, 0.707f},
            // Left face (normal = -X)
            {0.0f, -0.707f, 0.0f, 0.707f},
            {0.0f, -0.707f, 0.0f, 0.707f},
            {0.0f, -0.707f, 0.0f, 0.707f},
            {0.0f, -0.707f, 0.0f, 0.707f}};

        // Indices (24 vertices now, not 8)
        static const uint16_t indices[] = {
            // Front
            0, 1, 2, 2, 3, 0,
            // Back
            4, 5, 6, 6, 7, 4,
            // Top
            8, 9, 10, 10, 11, 8,
            // Bottom
            12, 13, 14, 14, 15, 12,
            // Right
            16, 17, 18, 18, 19, 16,
            // Left
            20, 21, 22, 22, 23, 20};

        // Add UV data for the cube (24 vertices, one per face-corner)
        static const filament::math::float2 UV_DATA[] = {
            // Front face
            {0, 0},
            {1, 0},
            {1, 1},
            {0, 1},
            // Back face
            {0, 0},
            {1, 0},
            {1, 1},
            {0, 1},
            // Top face
            {0, 0},
            {1, 0},
            {1, 1},
            {0, 1},
            // Bottom face
            {0, 0},
            {1, 0},
            {1, 1},
            {0, 1},
            // Right face
            {0, 0},
            {1, 0},
            {1, 1},
            {0, 1},
            // Left face
            {0, 0},
            {1, 0},
            {1, 1},
            {0, 1},
        };

        MaterialInstance *mi = getSharedMaterialInstance(engine);

        // Create vertex buffer with positions and tangent-frame quaternions (for lit material)
        VertexBuffer *vertexBuffer = // In your VertexBuffer::Builder, increase buffer count and add UV attributes:
            VertexBuffer::Builder()
                .vertexCount(24) // 24 vertices for the cube
                .bufferCount(4)  // Was 3 — now add one more for UVs
                .attribute(VertexAttribute::POSITION, 0, VertexBuffer::AttributeType::FLOAT3)
                .attribute(VertexAttribute::TANGENTS, 1, VertexBuffer::AttributeType::FLOAT4)
                .attribute(VertexAttribute::COLOR, 2, VertexBuffer::AttributeType::UBYTE4, 0, 0)
                .normalized(VertexAttribute::COLOR)
                .attribute(VertexAttribute::UV0, 3, VertexBuffer::AttributeType::FLOAT2)
                .attribute(VertexAttribute::UV1, 3, VertexBuffer::AttributeType::FLOAT2) // Point UV1 to same buffer
                .build(*engine);

        vertexBuffer->setBufferAt(*engine, 0,
                                  VertexBuffer::BufferDescriptor(vertices, sizeof(vertices), nullptr));
        vertexBuffer->setBufferAt(*engine, 1,
                                  VertexBuffer::BufferDescriptor(tangents, sizeof(tangents), nullptr));
        vertexBuffer->setBufferAt(*engine, 2,
                                  VertexBuffer::BufferDescriptor(colors, sizeof(colors), nullptr));
        vertexBuffer->setBufferAt(*engine, 3,
                                  VertexBuffer::BufferDescriptor(UV_DATA, sizeof(UV_DATA)));

        IndexBuffer *indexBuffer = IndexBuffer::Builder()
                                       .indexCount(36)
                                       .bufferType(IndexBuffer::IndexType::USHORT)
                                       .build(*engine);
        indexBuffer->setBuffer(*engine,
                               IndexBuffer::BufferDescriptor(indices, sizeof(indices), nullptr));

        utils::Entity entity = utils::EntityManager::get().create();
        RenderableManager::Builder(1)
            .boundingBox({{-1, -1, -1}, {1, 1, 1}})
            .material(0, mi)
            .geometry(0, RenderableManager::PrimitiveType::TRIANGLES, vertexBuffer, indexBuffer, 0, 36)
            .culling(false)
            .receiveShadows(false)
            .castShadows(false)
            .build(*engine, entity);

        auto &tcm = engine->getTransformManager();
        tcm.create(entity);
        math::mat4f transform = math::mat4f::translation(position) * math::mat4f::scaling(scale);
        tcm.setTransform(tcm.getInstance(entity), transform);

        scene->addEntity(entity);
        std::cout << "DEBUG: Created 3D cube" << std::endl;
        return entity;
    }

    // Simple 2D triangle for testing - matches hellotriangle example
    utils::Entity Primitives::createTriangle(Engine *engine, Scene *scene)
    {
        // Simple 2D triangle vertices (x, y only - z=0 implied)
        static float vertices[] = {
            0.0f, 1.0f,   // Top
            -1.0f, -1.0f, // Bottom left
            1.0f, -1.0f   // Bottom right
        };

        static uint16_t indices[] = {0, 1, 2};

        MaterialProvider *provider = getMaterialProvider(engine);
        MaterialKey key = {}; // zero-initialize = simplest PBR, no textures
        key.alphaMode = AlphaMode::OPAQUE;
        // key.hasBaseColorTexture = true;       // set this if you want a texture
        // key.doubleSided = true;               // set this for two-sided
        // key.unlit = true;                     // set this for unlit shading

        UvMap uvmap;
        MaterialInstance *mi = provider->createMaterialInstance(&key, &uvmap, "my_cube");

        // 4. Set PBR parameters on the instance
        mi->setParameter("baseColorFactor", math::float4{0.8f, 0.2f, 0.1f, 1.0f}); // color
        mi->setParameter("metallicFactor", 0.0f);
        mi->setParameter("roughnessFactor", 0.8f);
        mi->setParameter("emissiveFactor", math::float3{0.0f});
        mi->setParameter("reflectance", 0.5f);

        // Create vertex buffer with FLOAT2 (like hellotriangle)
        VertexBuffer *vertexBuffer = VertexBuffer::Builder()
                                         .vertexCount(3)
                                         .bufferCount(1)
                                         .attribute(VertexAttribute::POSITION, 0, VertexBuffer::AttributeType::FLOAT2, 0, 2 * sizeof(float))
                                         .build(*engine);
        vertexBuffer->setBufferAt(*engine, 0,
                                  VertexBuffer::BufferDescriptor(vertices, sizeof(vertices), nullptr));

        IndexBuffer *indexBuffer = IndexBuffer::Builder()
                                       .indexCount(3)
                                       .bufferType(IndexBuffer::IndexType::USHORT)
                                       .build(*engine);
        indexBuffer->setBuffer(*engine,
                               IndexBuffer::BufferDescriptor(indices, sizeof(indices), nullptr));

        utils::Entity entity = utils::EntityManager::get().create();
        RenderableManager::Builder(1)
            .boundingBox({{-1, -1, -1}, {1, 1, 1}})
            .material(0, mi)
            .geometry(0, RenderableManager::PrimitiveType::TRIANGLES, vertexBuffer, indexBuffer, 0, 3)
            .culling(false)
            .receiveShadows(false)
            .castShadows(false)
            .build(*engine, entity);

        // Set up transform manager (required for rendering like in hellotriangle)
        auto &tcm = engine->getTransformManager();
        tcm.create(entity);
        tcm.setTransform(tcm.getInstance(entity), math::mat4f(1.0f)); // Identity matrix

        scene->addEntity(entity);
        std::cout << "DEBUG: Created 2D triangle for testing" << std::endl;
        return entity;
    }
}