#pragma once

#include <gltfio/AssetLoader.h>
#include <gltfio/FilamentAsset.h>
#include <gltfio/MaterialProvider.h>
#include <gltfio/ResourceLoader.h>
#include <gltfio/TextureProvider.h>
#include <gltfio/materials/uberarchive.h> 

#include <fstream>
#include <vector>
#include <iostream>

using namespace filament;
using namespace gltfio;

namespace filament
{
    class GltfLoader
    {
        public:
            static FilamentAsset* loadFromFile(Engine* engine, const std::string& filePath);

        private:
            static MaterialProvider* materialProvider;
            static AssetLoader* assetLoader;
            static TextureProvider* textureProvider;
            static ResourceLoader* resourceLoader;

            static std::vector<uint8_t> readFileToBuffer(const std::string& filePath);
            static void createMaterialProvider(Engine* engine);
            static void createAssetLoader(Engine* engine);
            static void createTextureProvider(Engine* engine);
            static void createResourceLoader(Engine* engine);

    };
}