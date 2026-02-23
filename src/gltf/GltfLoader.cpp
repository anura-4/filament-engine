#include "GltfLoader.h"

namespace filament
{
    filament::gltfio::MaterialProvider *filament::GltfLoader::materialProvider = nullptr;
    filament::gltfio::AssetLoader *filament::GltfLoader::assetLoader = nullptr;
    filament::gltfio::TextureProvider *filament::GltfLoader::textureProvider = nullptr;
    filament::gltfio::ResourceLoader *filament::GltfLoader::resourceLoader = nullptr;
    
    FilamentAsset *GltfLoader::loadFromFile(Engine *engine, const std::string &filePath)
    {
        if (materialProvider == nullptr)
        {
            createMaterialProvider(engine);
        }

        if (assetLoader == nullptr)
        {
            createAssetLoader(engine);
        }

        if(textureProvider == nullptr)
        {
            createTextureProvider(engine);
        }

        if(resourceLoader == nullptr)
        {
            createResourceLoader(engine);
        }

        std::vector<uint8_t> fileBuffer = readFileToBuffer(filePath);

        if (fileBuffer.empty())
        {
            std::cerr << "ERROR: Failed to load glTF file: " << filePath << std::endl;
            return nullptr;
        }
        else
        {
            std::cout << "Loaded glTF file: " << filePath << " (" << fileBuffer.size() << " bytes)" << std::endl;

            FilamentAsset *asset = assetLoader->createAsset(
                fileBuffer.data(),
                static_cast<uint32_t>(fileBuffer.size()));

            if (asset == nullptr)
            {
                std::cerr << "ERROR: Failed to create FilamentAsset from file: " << filePath << std::endl;
                return nullptr;
            }
            else
            {
                bool success = resourceLoader->loadResources(asset);

                if(!success)
                {
                    std::cerr << "ERROR: Failed to load resources for asset from file: " << filePath << std::endl;
                    return nullptr;
                }
                else
                {
                    std::cout << "Successfully loaded asset from file: " << filePath << std::endl;
                    return asset;
                }
            }
        }

        return nullptr;
    }

    void GltfLoader::createMaterialProvider(Engine *engine)
    {
        materialProvider = createUbershaderProvider(
            engine,
            UBERARCHIVE_DEFAULT_DATA,
            UBERARCHIVE_DEFAULT_SIZE);
    }

    void GltfLoader::createAssetLoader(Engine *engine)
    {
        assetLoader = AssetLoader::create({
            .engine = engine,
            .materials = materialProvider,
            .names = nullptr,
        });
    }

    void GltfLoader::createTextureProvider(Engine *engine)
    {
        textureProvider = createStbProvider(engine);
        //TODO: Might need a KTX2 provider in the future, but for now stb can handle the textures in our test model
    }

    void GltfLoader::createResourceLoader(Engine *engine)
    {
        resourceLoader = new ResourceLoader({
            .engine = engine,
            .normalizeSkinningWeights = true
        });

        resourceLoader->addTextureProvider("image/png", textureProvider);
        resourceLoader->addTextureProvider("image/jpeg", textureProvider);
    }

    std::vector<uint8_t> GltfLoader::readFileToBuffer(const std::string &filePath)
    {
        std::ifstream file(filePath, std::ios::binary | std::ios::ate);
        if (!file.is_open())
        {
            std::cerr << "ERROR: Could not open file: " << filePath << std::endl;
            return {};
        }

        std::streamsize size = file.tellg();
        file.seekg(0, std::ios::beg);

        std::vector<uint8_t> buffer(static_cast<size_t>(size));
        if (!file.read(reinterpret_cast<char *>(buffer.data()), size))
        {
            std::cerr << "ERROR: Could not read file: " << filePath << std::endl;
            return {};
        }

        return buffer;
    }
}