#include "scan3d/Texture.hpp"

#include <GL/freeglut.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <vector>

namespace scan3d {
namespace {

bool nextPpmToken(std::istream& in,std::string& token) {
    while (in>>token) {
        if (!token.empty()&&token[0]=='#') { std::string rest; std::getline(in,rest); continue; }
        return true;
    }
    return false;
}

bool loadPPM(const std::filesystem::path& path,int& w,int& h,std::vector<unsigned char>& pixels,std::string& error) {
    std::ifstream in(path,std::ios::binary);
    if (!in) { error="No se pudo abrir la textura."; return false; }
    std::string magic,token;
    if (!nextPpmToken(in,magic)||(magic!="P3"&&magic!="P6") ||
        !nextPpmToken(in,token)) { error="PPM inválido."; return false; }
    w=std::stoi(token); nextPpmToken(in,token); h=std::stoi(token);
    nextPpmToken(in,token); const int maxValue=std::stoi(token);
    if (w<=0||h<=0||maxValue<=0||maxValue>255) { error="Dimensiones PPM inválidas."; return false; }
    pixels.resize(static_cast<std::size_t>(w*h*3));
    if (magic=="P6") {
        in.get();
        in.read(reinterpret_cast<char*>(pixels.data()),static_cast<std::streamsize>(pixels.size()));
    } else {
        for (auto& p:pixels) { if (!nextPpmToken(in,token)) return false; p=static_cast<unsigned char>(std::stoi(token)); }
    }
    if (!in) { error="Datos PPM incompletos."; return false; }
    return true;
}

#pragma pack(push,1)
struct BmpFileHeader { std::uint16_t type; std::uint32_t size; std::uint16_t r1,r2; std::uint32_t offset; };
struct BmpInfoHeader {
    std::uint32_t size; std::int32_t width,height; std::uint16_t planes,bits;
    std::uint32_t compression,imageSize; std::int32_t xppm,yppm; std::uint32_t used,important;
};
#pragma pack(pop)

bool loadBMP(const std::filesystem::path& path,int& w,int& h,std::vector<unsigned char>& pixels,std::string& error) {
    std::ifstream in(path,std::ios::binary);
    BmpFileHeader fh{}; BmpInfoHeader ih{};
    if (!in.read(reinterpret_cast<char*>(&fh),sizeof(fh)) ||
        !in.read(reinterpret_cast<char*>(&ih),sizeof(ih)) ||
        fh.type!=0x4D42 || ih.bits!=24 || ih.compression!=0) {
        error="BMP no compatible (se requiere BMP RGB de 24 bits)."; return false;
    }
    w=ih.width; h=std::abs(ih.height);
    const int rowBytes=((w*3+3)/4)*4;
    std::vector<unsigned char> row(static_cast<std::size_t>(rowBytes));
    pixels.resize(static_cast<std::size_t>(w*h*3));
    in.seekg(fh.offset);
    for (int y=0;y<h;++y) {
        in.read(reinterpret_cast<char*>(row.data()),rowBytes);
        const int dstY=ih.height>0?h-1-y:y;
        for (int x=0;x<w;++x) {
            const auto src=static_cast<std::size_t>(x*3),dst=static_cast<std::size_t>((dstY*w+x)*3);
            pixels[dst]=row[src+2]; pixels[dst+1]=row[src+1]; pixels[dst+2]=row[src];
        }
    }
    return static_cast<bool>(in);
}

} // namespace

TextureCache::~TextureCache() { clear(); }
void TextureCache::clear() {
    for (const auto& [key,id]:textures_) { (void)key; glDeleteTextures(1,&id); }
    textures_.clear();
}
unsigned int TextureCache::get(const std::filesystem::path& path,std::string& error) {
    const std::string key=std::filesystem::absolute(path).lexically_normal().string();
    if (auto it=textures_.find(key);it!=textures_.end()) return it->second;
    int w=0,h=0; std::vector<unsigned char> pixels;
    std::string ext=path.extension().string();
    std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
    bool ok=ext==".bmp"?loadBMP(path,w,h,pixels,error):loadPPM(path,w,h,pixels,error);
    if (!ok) return 0;
    unsigned int id=0;
    glGenTextures(1,&id); glBindTexture(GL_TEXTURE_2D,id);
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
    gluBuild2DMipmaps(GL_TEXTURE_2D,GL_RGB,w,h,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
    textures_[key]=id; error.clear(); return id;
}

} // namespace scan3d

