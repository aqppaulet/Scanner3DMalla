#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>

namespace scan3d {

class TextureCache {
public:
    ~TextureCache();
    unsigned int get(const std::filesystem::path& path,std::string& error);
    void clear();

private:
    std::unordered_map<std::string,unsigned int> textures_;
};

} // namespace scan3d

