#include <algorithm>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "scan3d/ModelIO.hpp"
#include "scan3d/Voxel.hpp"

namespace fs=std::filesystem;

int main(int argc,char** argv) {
    if (argc<3) {
        std::cout<<"Uso: scan_reconstruct <carpeta_ASC_o_RGE> <salida.obj|salida.ply>\n"
                    "  ASC: [--voxel mm] [--min-samples n] [--registration archivo]\n"
                    "  RGE: [--stride pixeles] [--max-edge mm] [--crop-radius mm] "
                    "[--center-x mm] [--center-z mm] [--weld mm] "
                    "[--min-support n] [--min-component caras] "
                    "[--keep-largest 0|1] [--smooth iteraciones] [--rotate-x grados]\n"
                    "       [--detail-top 0..1] [--detail-max-edge mm] "
                    "[--detail-min-component caras] [--detail-smooth-scale 0..1] "
                    "[--detail-fill-holes aristas]\n";
        return 1;
    }
    const fs::path input=argv[1],output=argv[2];
    scan3d::ReconstructionOptions options;
    scan3d::OrderedReconstructionOptions orderedOptions;
    for (int i=3;i+1<argc;i+=2) {
        const std::string key=argv[i];
        if (key=="--voxel") options.voxelSize=std::stof(argv[i+1]);
        else if (key=="--min-samples") options.minimumSamplesPerVoxel=std::stoi(argv[i+1]);
        else if (key=="--registration") {
            options.registrationFile=argv[i+1];
            options.requireRegistration=true;
        }
        else if (key=="--stride") orderedOptions.pixelStride=std::stoi(argv[i+1]);
        else if (key=="--max-edge") orderedOptions.maximumEdgeLength=std::stof(argv[i+1]);
        else if (key=="--crop-radius") orderedOptions.radialCropRadius=std::stof(argv[i+1]);
        else if (key=="--center-x") orderedOptions.radialCropCenterX=std::stof(argv[i+1]);
        else if (key=="--center-z") orderedOptions.radialCropCenterZ=std::stof(argv[i+1]);
        else if (key=="--weld") orderedOptions.weldDistance=std::stof(argv[i+1]);
        else if (key=="--min-support") orderedOptions.minimumScanSupport=std::stoi(argv[i+1]);
        else if (key=="--min-component")
            orderedOptions.minimumComponentFaces=static_cast<std::size_t>(std::stoull(argv[i+1]));
        else if (key=="--keep-largest") orderedOptions.keepLargestComponent=std::stoi(argv[i+1])!=0;
        else if (key=="--smooth") orderedOptions.smoothingIterations=std::stoi(argv[i+1]);
        else if (key=="--rotate-x") orderedOptions.rotateXDegrees=std::stof(argv[i+1]);
        else if (key=="--detail-top") {
            orderedOptions.detailRegionEnabled=true;
            orderedOptions.detailTopFraction=std::stof(argv[i+1]);
        }
        else if (key=="--detail-max-edge") {
            orderedOptions.detailRegionEnabled=true;
            orderedOptions.detailMaximumEdgeLength=std::stof(argv[i+1]);
        }
        else if (key=="--detail-min-component") {
            orderedOptions.detailRegionEnabled=true;
            orderedOptions.detailMinimumComponentFaces=
                static_cast<std::size_t>(std::stoull(argv[i+1]));
        }
        else if (key=="--detail-smooth-scale") {
            orderedOptions.detailRegionEnabled=true;
            orderedOptions.detailSmoothingScale=std::stof(argv[i+1]);
        }
        else if (key=="--detail-fill-holes") {
            orderedOptions.detailRegionEnabled=true;
            orderedOptions.detailMaximumHoleEdges=std::stoi(argv[i+1]);
        }
        else { std::cerr<<"Opción desconocida: "<<key<<'\n'; return 2; }
    }
    std::vector<fs::path> ascFiles,rgeFiles;
    if (fs::is_directory(input)) {
        for (const auto& e:fs::directory_iterator(input)) {
            if (!e.is_regular_file()) continue;
            if (e.path().extension()==".asc") ascFiles.push_back(e.path());
            else if (e.path().extension()==".rge") rgeFiles.push_back(e.path());
        }
    } else if (input.extension()==".asc") ascFiles.push_back(input);
    else if (input.extension()==".rge") rgeFiles.push_back(input);
    std::sort(ascFiles.begin(),ascFiles.end());
    std::sort(rgeFiles.begin(),rgeFiles.end());
    if (options.registrationFile.empty() && fs::is_directory(input)) {
        const fs::path automatic=input.parent_path()/"registration"/"shining_transforms.txt";
        if (fs::is_regular_file(automatic)) {
            options.registrationFile=automatic;
            options.requireRegistration=true;
        }
    }
    scan3d::ReconstructionStats stats;
    std::string error;
    scan3d::MeshPtr mesh;
    if (!rgeFiles.empty()) {
        std::cout<<"Reconstrucción ordenada Shining 3D: "<<rgeFiles.size()
                 <<" capturas RGE, stride "<<orderedOptions.pixelStride
                 <<", arista máxima "<<orderedOptions.maximumEdgeLength<<" mm";
        if (orderedOptions.radialCropRadius>0.0f)
            std::cout<<", recorte radial "<<orderedOptions.radialCropRadius<<" mm alrededor de ("
                     <<orderedOptions.radialCropCenterX<<", "
                     <<orderedOptions.radialCropCenterZ<<")";
        if (orderedOptions.weldDistance>0.0f)
            std::cout<<", fusión "<<orderedOptions.weldDistance<<" mm"
                     <<", soporte "<<orderedOptions.minimumScanSupport;
        if (orderedOptions.keepLargestComponent) std::cout<<", componente principal";
        else if (orderedOptions.minimumComponentFaces>0)
            std::cout<<", componentes >= "<<orderedOptions.minimumComponentFaces<<" caras";
        if (orderedOptions.smoothingIterations>0)
            std::cout<<", suavizado "<<orderedOptions.smoothingIterations;
        if (orderedOptions.rotateXDegrees!=0.0f)
            std::cout<<", rotación X "<<orderedOptions.rotateXDegrees<<" grados";
        if (orderedOptions.detailRegionEnabled)
            std::cout<<", detalle superior desde "<<orderedOptions.detailTopFraction
                     <<", arista local "<<orderedOptions.detailMaximumEdgeLength<<" mm"
                     <<", componente local >= "<<orderedOptions.detailMinimumComponentFaces
                     <<", suavizado local x"<<orderedOptions.detailSmoothingScale
                     <<", huecos <= "<<orderedOptions.detailMaximumHoleEdges<<" aristas";
        std::cout<<'\n';
        mesh=scan3d::reconstructRGE(rgeFiles,orderedOptions,stats,error,
            [](const std::string& message){ std::cout<<"  "<<message<<'\n'; });
    } else {
        std::cout<<"Reconstrucción voxel Shining 3D: "<<ascFiles.size()<<" capturas, voxel "
                 <<options.voxelSize<<" mm";
        if (!options.registrationFile.empty())
            std::cout<<", registro "<<options.registrationFile.string();
        std::cout<<'\n';
        mesh=scan3d::reconstructASC(ascFiles,options,stats,error,
            [](const std::string& message){ std::cout<<"  "<<message<<'\n'; });
    }
    if (!mesh) { std::cerr<<"Error: "<<error<<'\n'; return 3; }
    fs::create_directories(output.has_parent_path()?output.parent_path():fs::current_path());
    bool ok=false;
    if (output.extension()==".ply") ok=scan3d::ModelIO::savePLY(*mesh,output,error);
    else ok=scan3d::ModelIO::saveOBJ(*mesh,output,error);
    if (!ok) { std::cerr<<"Error: "<<error<<'\n'; return 4; }
    std::cout<<"Listo: "<<stats.inputPoints<<" puntos, "<<stats.registeredFiles
             <<" capturas registradas";
    if (stats.occupiedVoxels) std::cout<<" -> "<<stats.occupiedVoxels<<" voxeles";
    std::cout<<" -> "<<stats.outputVertices<<" vértices, "
             <<stats.outputFaces<<" caras\nSalida: "<<fs::absolute(output).string()<<'\n';
    return 0;
}
