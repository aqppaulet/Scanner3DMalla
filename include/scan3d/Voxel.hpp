#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "scan3d/Scene.hpp"

namespace scan3d {

struct ReconstructionOptions {
    float voxelSize=4.0f;
    int minimumSamplesPerVoxel=2;
    std::size_t maximumVoxels=1500000;
    std::filesystem::path registrationFile;
    bool requireRegistration=false;
};

struct ReconstructionStats {
    std::size_t filesRead=0;
    std::size_t registeredFiles=0;
    std::size_t inputPoints=0;
    std::size_t occupiedVoxels=0;
    std::size_t outputVertices=0;
    std::size_t outputFaces=0;
    AABB inputBounds;
};

struct OrderedReconstructionOptions {
    int pixelStride=4;
    float maximumEdgeLength=4.0f;
    std::size_t maximumVertices=2500000;
    float radialCropRadius=0.0f;
    float radialCropCenterX=0.0f;
    float radialCropCenterZ=0.0f;
    float weldDistance=0.0f;
    int minimumScanSupport=1;
    std::size_t minimumComponentFaces=0;
    bool keepLargestComponent=false;
    int smoothingIterations=0;
    float rotateXDegrees=0.0f;
    bool detailRegionEnabled=false;
    float detailTopFraction=0.55f;
    float detailMaximumEdgeLength=3.0f;
    std::size_t detailMinimumComponentFaces=60;
    float detailSmoothingScale=0.25f;
    int detailMaximumHoleEdges=0;
    bool centerOutput=true;
};

using ProgressCallback=std::function<void(const std::string&)>;

MeshPtr reconstructASC(const std::vector<std::filesystem::path>& files,
                       const ReconstructionOptions& options,
                       ReconstructionStats& stats, std::string& error,
                       ProgressCallback progress={});

MeshPtr reconstructRGE(const std::vector<std::filesystem::path>& files,
                       const OrderedReconstructionOptions& options,
                       ReconstructionStats& stats, std::string& error,
                       ProgressCallback progress={});

enum class BooleanOperation { Union, Intersection, Difference };

MeshPtr booleanVoxelCSG(const SceneObject& a, const SceneObject& b,
                       BooleanOperation operation, int resolution,
                       std::string& error);

} // namespace scan3d
