#include "Primitives.h"
#include "resources.h"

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
    // Static material storage
    static Material *s_defaultMaterial = nullptr;

    Material *Primitives::getDefaultMaterial(Engine *engine)
    {
        std::cout << "DEBUG: Loading default material..." << std::endl;
        if (!s_defaultMaterial)
        {
            std::cout << "DEBUG: Default material not loaded, building from resources..." << std::endl;
            s_defaultMaterial = Material::Builder()
                                    .package((void *)RESOURCES_RESOURCES_DATA, RESOURCES_RESOURCES_SIZE)
                                    .build(*engine);
            std::cout << "DEBUG: Default material loaded" << std::endl;
        }
        
        return s_defaultMaterial;
    }

    void Primitives::cleanup(Engine *engine)
    {
        if (s_defaultMaterial)
        {
            engine->destroy(s_defaultMaterial);
            s_defaultMaterial = nullptr;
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

    utils::Entity Primitives::createRenderable(Engine *engine, Scene *scene, VertexBuffer *vertexBuffer, IndexBuffer *indexBuffer, uint32_t indexCount, const Box &boundingBox)
    {
        Material *material = getDefaultMaterial(engine);

        std::cout << "DEBUG: Material pointer: " << material << std::endl;
        std::cout << "DEBUG: Material is null: " << (material == nullptr ? "YES" : "NO") << std::endl;

        if (!material)
        {
            std::cerr << "Failed to load material! Skipping cube creation." << std::endl;
            return utils::Entity();
        }

        std::cout << "DEBUG: Creating material instance..." << std::endl;
        MaterialInstance *materialInstance = material->createInstance();
        std::cout << "DEBUG: MaterialInstance pointer: " << materialInstance << std::endl;

        materialInstance->setParameter("baseColor", math::float3{1.0f, 1.0f, 0.0f});  // BRIGHT YELLOW
        materialInstance->setParameter("roughness", 0.4f);
        materialInstance->setParameter("metallic", 0.0f);
        materialInstance->setParameter("reflectance", 0.5f);
        materialInstance->setParameter("emissive", math::float4{0.0f, 0.0f, 0.0f, 0.0f});
        std::cout << "DEBUG: Set lit material parameters" << std::endl;

        utils::Entity entity = utils::EntityManager::get().create();
        std::cout << "DEBUG: Created entity: " << entity.getId() << std::endl;

        RenderableManager::Builder(1)
            .boundingBox(boundingBox)
            .material(0, materialInstance)
            .geometry(0, RenderableManager::PrimitiveType::TRIANGLES, vertexBuffer, indexBuffer, 0, indexCount)
            .culling(false)
            .castShadows(false)
            .receiveShadows(false)
            .build(*engine, entity);

        std::cout << "DEBUG: Built renderable" << std::endl;

        // Add to scene first (like hellotriangle - no explicit transform setup needed)
        scene->addEntity(entity);
        std::cout << "DEBUG: Added entity to scene" << std::endl;

        auto &rcm = engine->getRenderableManager();
        auto instance = rcm.getInstance(entity);
        std::cout << "DEBUG: Renderable instance valid: " << (instance.isValid() ? "YES" : "NO") << std::endl;
        if (instance.isValid())
        {
            std::cout << "DEBUG: Primitive count: " << rcm.getPrimitiveCount(instance) << std::endl;
        }

        return entity;
    }

    utils::Entity Primitives::createCube(Engine *engine, Scene *scene)
    {
        // Clean cube vertices - 24 vertices (4 per face), each with x,y,z
        static float vertices[] = {
            // Front face (z = 1)
            -1.0f, -1.0f,  1.0f,  // 0: bottom-left
             1.0f, -1.0f,  1.0f,  // 1: bottom-right
             1.0f,  1.0f,  1.0f,  // 2: top-right
            -1.0f,  1.0f,  1.0f,  // 3: top-left
            
            // Back face (z = -1)
            -1.0f, -1.0f, -1.0f,  // 4: bottom-left
            -1.0f,  1.0f, -1.0f,  // 5: top-left
             1.0f,  1.0f, -1.0f,  // 6: top-right
             1.0f, -1.0f, -1.0f,  // 7: bottom-right
            
            // Top face (y = 1)
            -1.0f,  1.0f, -1.0f,  // 8
            -1.0f,  1.0f,  1.0f,  // 9
             1.0f,  1.0f,  1.0f,  // 10
             1.0f,  1.0f, -1.0f,  // 11
            
            // Bottom face (y = -1)
            -1.0f, -1.0f, -1.0f,  // 12
             1.0f, -1.0f, -1.0f,  // 13
             1.0f, -1.0f,  1.0f,  // 14
            -1.0f, -1.0f,  1.0f,  // 15
            
            // Right face (x = 1)
             1.0f, -1.0f, -1.0f,  // 16
             1.0f,  1.0f, -1.0f,  // 17
             1.0f,  1.0f,  1.0f,  // 18
             1.0f, -1.0f,  1.0f,  // 19
            
            // Left face (x = -1)
            -1.0f, -1.0f, -1.0f,  // 20
            -1.0f, -1.0f,  1.0f,  // 21
            -1.0f,  1.0f,  1.0f,  // 22
            -1.0f,  1.0f, -1.0f,  // 23
        };

        // Counter-clockwise winding for front faces
        static uint16_t indices[] = {
            0,  1,  2,   0,  2,  3,   // Front
            4,  5,  6,   4,  6,  7,   // Back
            8,  9,  10,  8,  10, 11,  // Top
            12, 13, 14,  12, 14, 15,  // Bottom
            16, 17, 18,  16, 18, 19,  // Right
            20, 21, 22,  20, 22, 23   // Left
        };

        // Tangent-frame quaternions for per-face normals (required by lit material)
        // Each quaternion (x,y,z,w) encodes the TBN frame: normal = q * (0,0,1) * q^-1
        static const float S = 0.70710678f; // sqrt(2)/2
        static float tangents[] = {
            // Front face (z+): normal=(0,0,1)
             0,  0,  0,  1,   0,  0,  0,  1,   0,  0,  0,  1,   0,  0,  0,  1,
            // Back face (z-): normal=(0,0,-1)
             0,  1,  0,  1e-4f,   0,  1,  0,  1e-4f,   0,  1,  0,  1e-4f,   0,  1,  0,  1e-4f,
            // Top face (y+): normal=(0,1,0)
            -S,  0,  0,  S,  -S,  0,  0,  S,  -S,  0,  0,  S,  -S,  0,  0,  S,
            // Bottom face (y-): normal=(0,-1,0)
             S,  0,  0,  S,   S,  0,  0,  S,   S,  0,  0,  S,   S,  0,  0,  S,
            // Right face (x+): normal=(1,0,0)
             0,  S,  0,  S,   0,  S,  0,  S,   0,  S,  0,  S,   0,  S,  0,  S,
            // Left face (x-): normal=(-1,0,0)
             0, -S,  0,  S,   0, -S,  0,  S,   0, -S,  0,  S,   0, -S,  0,  S,
        };

        Material *material = getDefaultMaterial(engine);
        if (!material) return utils::Entity();

        MaterialInstance *materialInstance = material->createInstance();
        // Set lit material parameters
        materialInstance->setParameter("baseColor", math::float3{1.0f, 1.0f, 0.0f});  // YELLOW
        materialInstance->setParameter("roughness", 0.4f);
        materialInstance->setParameter("metallic", 0.0f);
        materialInstance->setParameter("reflectance", 0.5f);
        materialInstance->setParameter("emissive", math::float4{0.0f, 0.0f, 0.0f, 0.0f});

        // Create vertex buffer with positions and tangent-frame quaternions (for lit material)
        VertexBuffer *vertexBuffer = VertexBuffer::Builder()
            .vertexCount(24)
            .bufferCount(2)
            .attribute(VertexAttribute::POSITION, 0, VertexBuffer::AttributeType::FLOAT3, 0, 3 * sizeof(float))
            .attribute(VertexAttribute::TANGENTS, 1, VertexBuffer::AttributeType::FLOAT4, 0, 4 * sizeof(float))
            .build(*engine);
        vertexBuffer->setBufferAt(*engine, 0,
            VertexBuffer::BufferDescriptor(vertices, sizeof(vertices), nullptr));
        vertexBuffer->setBufferAt(*engine, 1,
            VertexBuffer::BufferDescriptor(tangents, sizeof(tangents), nullptr));

        IndexBuffer *indexBuffer = IndexBuffer::Builder()
            .indexCount(36)
            .bufferType(IndexBuffer::IndexType::USHORT)
            .build(*engine);
        indexBuffer->setBuffer(*engine,
            IndexBuffer::BufferDescriptor(indices, sizeof(indices), nullptr));

        utils::Entity entity = utils::EntityManager::get().create();
        RenderableManager::Builder(1)
            .boundingBox({{-1, -1, -1}, {1, 1, 1}})
            .material(0, materialInstance)
            .geometry(0, RenderableManager::PrimitiveType::TRIANGLES, vertexBuffer, indexBuffer, 0, 36)
            .culling(false)
            .receiveShadows(false)
            .castShadows(false)
            .build(*engine, entity);

        scene->addEntity(entity);
        std::cout << "DEBUG: Created 3D cube" << std::endl;
        return entity;
    }

    // Simple 2D triangle for testing - matches hellotriangle example
    utils::Entity Primitives::createTriangle(Engine *engine, Scene *scene)
    {
        // Simple 2D triangle vertices (x, y only - z=0 implied)
        static float vertices[] = {
            0.0f, 1.0f,    // Top
            -1.0f, -1.0f,  // Bottom left
            1.0f, -1.0f    // Bottom right
        };

        static uint16_t indices[] = {0, 1, 2};

        Material *material = getDefaultMaterial(engine);
        if (!material) return utils::Entity();

        MaterialInstance *materialInstance = material->createInstance();
        materialInstance->setParameter("baseColor", math::float3{1.0f, 0.0f, 0.0f});  // RED
        materialInstance->setParameter("roughness", 0.4f);
        materialInstance->setParameter("metallic", 0.0f);
        materialInstance->setParameter("reflectance", 0.5f);
        materialInstance->setParameter("emissive", math::float4{0.0f, 0.0f, 0.0f, 0.0f});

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
            .material(0, materialInstance)
            .geometry(0, RenderableManager::PrimitiveType::TRIANGLES, vertexBuffer, indexBuffer, 0, 3)
            .culling(false)
            .receiveShadows(false)
            .castShadows(false)
            .build(*engine, entity);

        // Set up transform manager (required for rendering like in hellotriangle)
        auto &tcm = engine->getTransformManager();
        tcm.create(entity);
        tcm.setTransform(tcm.getInstance(entity), math::mat4f(1.0f));  // Identity matrix

        scene->addEntity(entity);
        std::cout << "DEBUG: Created 2D triangle for testing" << std::endl;
        return entity;
    }
}