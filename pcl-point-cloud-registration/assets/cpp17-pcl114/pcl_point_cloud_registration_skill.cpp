#include "pcl_point_cloud_registration_skill.h"

#include <pcl/common/transforms.h>
#include <pcl/features/normal_3d.h>
#include <pcl/filters/filter.h>
#include <pcl/filters/voxel_grid.h>
#include <pcl/io/pcd_io.h>
#include <pcl/io/ply_io.h>
#include <pcl/kdtree/kdtree_flann.h>
#include <pcl/registration/ia_ransac.h>
#include <pcl/registration/icp.h>
#include <pcl/search/kdtree.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <exception>
#include <limits>
#include <vector>

namespace pcl_registration_skill {

PCLPointCloudRegistrationSkill::RegistrationSkillParams::
    RegistrationSkillParams()
    : mode(RegistrationMode::kCoarseAndFine),
      voxel_leaf_size(0.05f),
      normal_radius(0.10f),
      fpfh_radius(0.25f),
      ransac_number_of_samples(3),
      ransac_min_sample_distance(0.05f),
      ransac_correspondence_randomness(5),
      ransac_max_correspondence_distance(0.15f),
      ransac_max_iterations(500),
      icp_max_correspondence_distance(0.10f),
      icp_max_iterations(50),
      icp_transformation_epsilon(1e-8),
      icp_euclidean_fitness_epsilon(1e-6),
      evaluation_max_correspondence_distance(0.10f),
      output_aligned_cloud(true) {}

PCLPointCloudRegistrationSkill::RegistrationSkillResult::
    RegistrationSkillResult()
    : success(false),
      error_code(kInvalidParameter),
      transform(Eigen::Matrix4f::Identity()),
      fitness_score(std::numeric_limits<double>::infinity()),
      rmse(std::numeric_limits<double>::infinity()),
      source_aligned(),
      message("Registration has not been executed.") {}

bool PCLPointCloudRegistrationSkill::RunFromFiles(
    const std::string& source_path,
    const std::string& target_path,
    const std::string& output_path,
    const RegistrationSkillParams& params,
    RegistrationSkillResult& result,
    std::string& error_message) {
  if (!RegisterFromFiles(source_path, target_path, params, result,
                         error_message)) {
    return false;
  }

  if (!output_path.empty() && params.output_aligned_cloud) {
    if (!SavePointCloud(output_path, result.source_aligned, error_message)) {
      return SetFailure(kFileReadFailure, error_message, result,
                        error_message);
    }
  }
  return true;
}

bool PCLPointCloudRegistrationSkill::RegisterFromFiles(
    const std::string& source_path,
    const std::string& target_path,
    const RegistrationSkillParams& params,
    RegistrationSkillResult& result,
    std::string& error_message) {
  result = RegistrationSkillResult();
  error_message.clear();

  try {
    CloudPtr source_cloud(new PointCloud());
    CloudPtr target_cloud(new PointCloud());
    if (!LoadPointCloud(source_path, source_cloud, error_message)) {
      return SetFailure(kFileReadFailure,
                        "Failed to load source cloud: " + error_message,
                        result, error_message);
    }
    if (!LoadPointCloud(target_path, target_cloud, error_message)) {
      return SetFailure(kFileReadFailure,
                        "Failed to load target cloud: " + error_message,
                        result, error_message);
    }
    return RegisterFromClouds(source_cloud, target_cloud, params, result,
                              error_message);
  } catch (const std::exception& exception) {
    return SetFailure(kFileReadFailure,
                      std::string("Point cloud file operation failed: ") +
                          exception.what(),
                      result, error_message);
  } catch (...) {
    return SetFailure(kFileReadFailure,
                      "Point cloud file operation failed with an unknown error.",
                      result, error_message);
  }
}

bool PCLPointCloudRegistrationSkill::RegisterFromClouds(
    const CloudConstPtr& source_cloud,
    const CloudConstPtr& target_cloud,
    const RegistrationSkillParams& params,
    RegistrationSkillResult& result,
    std::string& error_message) {
  result = RegistrationSkillResult();
  error_message.clear();
  int active_failure_code = kInvalidParameter;

  try {
    if (!ValidateParameters(params, error_message)) {
      return SetFailure(kInvalidParameter, error_message, result,
                        error_message);
    }
    if (!source_cloud || source_cloud->empty()) {
      return SetFailure(kEmptyPointCloud, "Source point cloud is empty.",
                        result, error_message);
    }
    if (!target_cloud || target_cloud->empty()) {
      return SetFailure(kEmptyPointCloud, "Target point cloud is empty.",
                        result, error_message);
    }

    CloudPtr clean_source;
    CloudPtr clean_target;
    CloudPtr filtered_source;
    CloudPtr filtered_target;
    if (!RemoveInvalidPoints(source_cloud, clean_source, error_message)) {
      return SetFailure(kEmptyPointCloud,
                        "Source cloud cleaning failed: " + error_message,
                        result, error_message);
    }
    if (!RemoveInvalidPoints(target_cloud, clean_target, error_message)) {
      return SetFailure(kEmptyPointCloud,
                        "Target cloud cleaning failed: " + error_message,
                        result, error_message);
    }
    if (!DownsamplePointCloud(clean_source, params.voxel_leaf_size,
                              filtered_source, error_message)) {
      return SetFailure(kEmptyPointCloud,
                        "Source cloud downsampling failed: " + error_message,
                        result, error_message);
    }
    if (!DownsamplePointCloud(clean_target, params.voxel_leaf_size,
                              filtered_target, error_message)) {
      return SetFailure(kEmptyPointCloud,
                        "Target cloud downsampling failed: " + error_message,
                        result, error_message);
    }

    Eigen::Matrix4f final_transform = Eigen::Matrix4f::Identity();
    if (UsesCoarseRegistration(params.mode)) {
      active_failure_code = kCoarseRegistrationFailure;
      NormalCloudPtr source_normals;
      NormalCloudPtr target_normals;
      FeatureCloudPtr source_features;
      FeatureCloudPtr target_features;
      if (!EstimateNormals(filtered_source, params.normal_radius,
                           source_normals, error_message) ||
          !EstimateNormals(filtered_target, params.normal_radius,
                           target_normals, error_message) ||
          !ComputeFpfhFeatures(filtered_source, source_normals,
                               params.fpfh_radius, source_features,
                               error_message) ||
          !ComputeFpfhFeatures(filtered_target, target_normals,
                               params.fpfh_radius, target_features,
                               error_message) ||
          !PerformCoarseRegistration(filtered_source, filtered_target,
                                     source_features, target_features, params,
                                     final_transform, error_message)) {
        return SetFailure(kCoarseRegistrationFailure, error_message, result,
                          error_message);
      }
    }

    if (UsesFineRegistration(params.mode)) {
      active_failure_code = kIcpRegistrationFailure;
      Eigen::Matrix4f refined_transform = Eigen::Matrix4f::Identity();
      if (!PerformFineRegistration(filtered_source, filtered_target, params,
                                   final_transform, refined_transform,
                                   error_message)) {
        return SetFailure(kIcpRegistrationFailure, error_message, result,
                          error_message);
      }
      final_transform = refined_transform;
    }

    double fitness_score = std::numeric_limits<double>::infinity();
    double rmse = std::numeric_limits<double>::infinity();
    if (!EvaluateRegistration(filtered_source, filtered_target,
                              final_transform,
                              params.evaluation_max_correspondence_distance,
                              fitness_score, rmse, error_message)) {
      return SetFailure(active_failure_code, error_message, result,
                        error_message);
    }

    CloudPtr aligned_source;
    if (params.output_aligned_cloud &&
        !TransformSourceCloud(clean_source, final_transform, aligned_source,
                              error_message)) {
      return SetFailure(active_failure_code, error_message, result,
                        error_message);
    }

    result.success = true;
    result.error_code = kSuccess;
    result.transform = final_transform;
    result.fitness_score = fitness_score;
    result.rmse = rmse;
    result.source_aligned = aligned_source;
    result.message = "Point cloud registration completed successfully.";
    error_message.clear();
    return true;
  } catch (const std::exception& exception) {
    return SetFailure(active_failure_code,
                      std::string("Registration pipeline failed: ") +
                          exception.what(),
                      result, error_message);
  } catch (...) {
    return SetFailure(active_failure_code,
                      "Registration pipeline failed with an unknown error.",
                      result, error_message);
  }
}

bool PCLPointCloudRegistrationSkill::ValidateParameters(
    const RegistrationSkillParams& params,
    std::string& error_message) {
  error_message.clear();
  if (params.mode != RegistrationMode::kCoarseOnly &&
      params.mode != RegistrationMode::kFineOnly &&
      params.mode != RegistrationMode::kCoarseAndFine) {
    error_message = "Registration mode is invalid.";
    return false;
  }
  if (!IsFinitePositive(params.voxel_leaf_size)) {
    error_message = "voxel_leaf_size must be finite and greater than zero.";
    return false;
  }
  if (!IsFinitePositive(params.evaluation_max_correspondence_distance)) {
    error_message =
        "evaluation_max_correspondence_distance must be finite and greater "
        "than zero.";
    return false;
  }

  if (UsesCoarseRegistration(params.mode)) {
    if (!IsFinitePositive(params.normal_radius)) {
      error_message = "normal_radius must be finite and greater than zero.";
      return false;
    }
    if (!IsFinitePositive(params.fpfh_radius) ||
        params.fpfh_radius <= params.normal_radius) {
      error_message =
          "fpfh_radius must be finite and greater than normal_radius.";
      return false;
    }
    if (params.ransac_number_of_samples < 3) {
      error_message = "ransac_number_of_samples must be at least 3.";
      return false;
    }
    if (!IsFinitePositive(params.ransac_min_sample_distance)) {
      error_message =
          "ransac_min_sample_distance must be finite and greater than zero.";
      return false;
    }
    if (params.ransac_correspondence_randomness <= 0) {
      error_message =
          "ransac_correspondence_randomness must be greater than zero.";
      return false;
    }
    if (!IsFinitePositive(params.ransac_max_correspondence_distance)) {
      error_message =
          "ransac_max_correspondence_distance must be finite and greater "
          "than zero.";
      return false;
    }
    if (params.ransac_max_iterations <= 0) {
      error_message = "ransac_max_iterations must be greater than zero.";
      return false;
    }
  }

  if (UsesFineRegistration(params.mode)) {
    if (!IsFinitePositive(params.icp_max_correspondence_distance)) {
      error_message =
          "icp_max_correspondence_distance must be finite and greater than "
          "zero.";
      return false;
    }
    if (params.icp_max_iterations <= 0) {
      error_message = "icp_max_iterations must be greater than zero.";
      return false;
    }
    if (!IsFiniteNonNegative(params.icp_transformation_epsilon)) {
      error_message =
          "icp_transformation_epsilon must be finite and nonnegative.";
      return false;
    }
    if (!IsFiniteNonNegative(params.icp_euclidean_fitness_epsilon)) {
      error_message =
          "icp_euclidean_fitness_epsilon must be finite and nonnegative.";
      return false;
    }
  }
  return true;
}

bool PCLPointCloudRegistrationSkill::LoadPointCloud(
    const std::string& input_path,
    CloudPtr& output_cloud,
    std::string& error_message) {
  error_message.clear();
  if (input_path.empty()) {
    error_message = "Input cloud path is empty.";
    return false;
  }

  try {
    std::string extension;
    if (!GetLowercaseExtension(input_path, extension)) {
      error_message = "Input cloud path has no file extension.";
      return false;
    }
    CloudPtr loaded_cloud(new PointCloud());
    int status = -1;
    if (extension == ".pcd") {
      status = pcl::io::loadPCDFile<PointType>(input_path, *loaded_cloud);
    } else if (extension == ".ply") {
      status = pcl::io::loadPLYFile<PointType>(input_path, *loaded_cloud);
    } else {
      error_message = "Unsupported input format. Only PCD and PLY are allowed.";
      return false;
    }
    if (status < 0) {
      error_message = "PCL could not read the input cloud file: " + input_path;
      return false;
    }
    output_cloud = loaded_cloud;
    return true;
  } catch (const std::exception& exception) {
    error_message = std::string("Point cloud loading failed: ") + exception.what();
    return false;
  } catch (...) {
    error_message = "Point cloud loading failed with an unknown error.";
    return false;
  }
}

bool PCLPointCloudRegistrationSkill::SavePointCloud(
    const std::string& output_path,
    const CloudConstPtr& cloud,
    std::string& error_message) {
  error_message.clear();
  if (output_path.empty()) {
    error_message = "Output cloud path is empty.";
    return false;
  }
  if (!cloud || cloud->empty()) {
    error_message = "Output cloud is empty.";
    return false;
  }

  try {
    std::string extension;
    if (!GetLowercaseExtension(output_path, extension)) {
      error_message = "Output cloud path has no file extension.";
      return false;
    }
    int status = -1;
    if (extension == ".pcd") {
      status = pcl::io::savePCDFileBinary(output_path, *cloud);
    } else if (extension == ".ply") {
      status = pcl::io::savePLYFileBinary(output_path, *cloud);
    } else {
      error_message = "Unsupported output format. Only PCD and PLY are allowed.";
      return false;
    }
    if (status < 0) {
      error_message = "PCL could not write the output cloud file: " + output_path;
      return false;
    }
    return true;
  } catch (const std::exception& exception) {
    error_message = std::string("Point cloud saving failed: ") + exception.what();
    return false;
  } catch (...) {
    error_message = "Point cloud saving failed with an unknown error.";
    return false;
  }
}

bool PCLPointCloudRegistrationSkill::RemoveInvalidPoints(
    const CloudConstPtr& input_cloud,
    CloudPtr& output_cloud,
    std::string& error_message) {
  error_message.clear();
  if (!input_cloud || input_cloud->empty()) {
    error_message = "Input cloud is empty.";
    return false;
  }
  try {
    PointCloud input_copy;
    input_copy.header = input_cloud->header;
    input_copy.points = input_cloud->points;
    input_copy.width = input_cloud->width;
    input_copy.height = input_cloud->height;
    input_copy.is_dense = false;
    input_copy.sensor_origin_ = input_cloud->sensor_origin_;
    input_copy.sensor_orientation_ = input_cloud->sensor_orientation_;
    CloudPtr clean_cloud(new PointCloud());
    std::vector<int> valid_indices;
    pcl::removeNaNFromPointCloud(input_copy, *clean_cloud, valid_indices);
    if (clean_cloud->empty()) {
      error_message = "Cloud is empty after invalid points are removed.";
      return false;
    }
    output_cloud = clean_cloud;
    return true;
  } catch (const std::exception& exception) {
    error_message = std::string("Point cloud cleaning failed: ") + exception.what();
    return false;
  } catch (...) {
    error_message = "Point cloud cleaning failed with an unknown error.";
    return false;
  }
}

bool PCLPointCloudRegistrationSkill::DownsamplePointCloud(
    const CloudConstPtr& input_cloud,
    float voxel_leaf_size,
    CloudPtr& output_cloud,
    std::string& error_message) {
  error_message.clear();
  if (!input_cloud || input_cloud->empty()) {
    error_message = "Input cloud is empty.";
    return false;
  }
  if (!IsFinitePositive(voxel_leaf_size)) {
    error_message = "Voxel leaf size must be finite and greater than zero.";
    return false;
  }
  try {
    CloudPtr filtered_cloud(new PointCloud());
    pcl::VoxelGrid<PointType> voxel_grid;
    voxel_grid.setInputCloud(input_cloud);
    voxel_grid.setLeafSize(voxel_leaf_size, voxel_leaf_size, voxel_leaf_size);
    voxel_grid.filter(*filtered_cloud);
    if (filtered_cloud->empty()) {
      error_message = "Cloud is empty after voxel grid downsampling.";
      return false;
    }
    output_cloud = filtered_cloud;
    return true;
  } catch (const std::exception& exception) {
    error_message = std::string("Point cloud downsampling failed: ") +
                    exception.what();
    return false;
  } catch (...) {
    error_message = "Point cloud downsampling failed with an unknown error.";
    return false;
  }
}

bool PCLPointCloudRegistrationSkill::EstimateNormals(
    const CloudConstPtr& input_cloud,
    float normal_radius,
    NormalCloudPtr& output_normals,
    std::string& error_message) {
  error_message.clear();
  if (!input_cloud || input_cloud->empty()) {
    error_message = "Input cloud is empty.";
    return false;
  }
  if (!IsFinitePositive(normal_radius)) {
    error_message = "Normal radius must be finite and greater than zero.";
    return false;
  }
  try {
    NormalCloudPtr normals(new NormalCloud());
    pcl::search::KdTree<PointType>::Ptr search_tree(
        new pcl::search::KdTree<PointType>());
    pcl::NormalEstimation<PointType, pcl::Normal> estimation;
    estimation.setInputCloud(input_cloud);
    estimation.setSearchMethod(search_tree);
    estimation.setRadiusSearch(normal_radius);
    estimation.compute(*normals);
    if (normals->size() != input_cloud->size() ||
        !AreNormalsFinite(*normals)) {
      error_message =
          "Normal estimation returned missing or non-finite normals.";
      return false;
    }
    output_normals = normals;
    return true;
  } catch (const std::exception& exception) {
    error_message = std::string("Normal estimation failed: ") + exception.what();
    return false;
  } catch (...) {
    error_message = "Normal estimation failed with an unknown error.";
    return false;
  }
}

bool PCLPointCloudRegistrationSkill::ComputeFpfhFeatures(
    const CloudConstPtr& input_cloud,
    const NormalCloudPtr& input_normals,
    float feature_radius,
    FeatureCloudPtr& output_features,
    std::string& error_message) {
  error_message.clear();
  if (!input_cloud || input_cloud->empty() || !input_normals ||
      input_normals->size() != input_cloud->size()) {
    error_message = "Cloud and normal inputs are empty or inconsistent.";
    return false;
  }
  if (!IsFinitePositive(feature_radius)) {
    error_message = "Feature radius must be finite and greater than zero.";
    return false;
  }
  try {
    FeatureCloudPtr features(new FeatureCloud());
    pcl::search::KdTree<PointType>::Ptr search_tree(
        new pcl::search::KdTree<PointType>());
    pcl::FPFHEstimation<PointType, pcl::Normal, pcl::FPFHSignature33>
        estimation;
    estimation.setInputCloud(input_cloud);
    estimation.setInputNormals(input_normals);
    estimation.setSearchMethod(search_tree);
    estimation.setRadiusSearch(feature_radius);
    estimation.compute(*features);
    if (features->size() != input_cloud->size() ||
        !AreFeaturesFinite(*features)) {
      error_message =
          "FPFH estimation returned missing or non-finite descriptors.";
      return false;
    }
    output_features = features;
    return true;
  } catch (const std::exception& exception) {
    error_message = std::string("FPFH feature computation failed: ") +
                    exception.what();
    return false;
  } catch (...) {
    error_message = "FPFH feature computation failed with an unknown error.";
    return false;
  }
}

bool PCLPointCloudRegistrationSkill::PerformCoarseRegistration(
    const CloudConstPtr& source_cloud,
    const CloudConstPtr& target_cloud,
    const FeatureCloudPtr& source_features,
    const FeatureCloudPtr& target_features,
    const RegistrationSkillParams& params,
    Eigen::Matrix4f& transform,
    std::string& error_message) {
  error_message.clear();
  if (!source_cloud || source_cloud->empty() || !target_cloud ||
      target_cloud->empty() || !source_features || !target_features ||
      source_features->size() != source_cloud->size() ||
      target_features->size() != target_cloud->size()) {
    error_message = "Coarse registration inputs are empty or inconsistent.";
    return false;
  }
  try {
    pcl::SampleConsensusInitialAlignment<PointType, PointType,
                                         pcl::FPFHSignature33>
        registration;
    registration.setInputSource(source_cloud);
    registration.setSourceFeatures(source_features);
    registration.setInputTarget(target_cloud);
    registration.setTargetFeatures(target_features);
    registration.setNumberOfSamples(params.ransac_number_of_samples);
    registration.setMinSampleDistance(params.ransac_min_sample_distance);
    registration.setCorrespondenceRandomness(
        params.ransac_correspondence_randomness);
    registration.setMaxCorrespondenceDistance(
        params.ransac_max_correspondence_distance);
    registration.setMaximumIterations(params.ransac_max_iterations);

    PointCloud aligned_cloud;
    registration.align(aligned_cloud);
    if (!registration.hasConverged()) {
      error_message = "Coarse registration did not converge.";
      return false;
    }
    const Eigen::Matrix4f candidate = registration.getFinalTransformation();
    if (!IsValidHomogeneousTransform(candidate)) {
      error_message = "Coarse registration returned an invalid matrix.";
      return false;
    }
    transform = candidate;
    return true;
  } catch (const std::exception& exception) {
    error_message = std::string("Coarse registration failed: ") +
                    exception.what();
    return false;
  } catch (...) {
    error_message = "Coarse registration failed with an unknown error.";
    return false;
  }
}

bool PCLPointCloudRegistrationSkill::PerformFineRegistration(
    const CloudConstPtr& source_cloud,
    const CloudConstPtr& target_cloud,
    const RegistrationSkillParams& params,
    const Eigen::Matrix4f& initial_transform,
    Eigen::Matrix4f& transform,
    std::string& error_message) {
  error_message.clear();
  if (!source_cloud || source_cloud->empty() || !target_cloud ||
      target_cloud->empty()) {
    error_message = "ICP inputs are empty.";
    return false;
  }
  if (!IsValidHomogeneousTransform(initial_transform)) {
    error_message = "ICP initial transformation is invalid.";
    return false;
  }
  try {
    pcl::IterativeClosestPoint<PointType, PointType> registration;
    registration.setInputSource(source_cloud);
    registration.setInputTarget(target_cloud);
    registration.setMaximumIterations(params.icp_max_iterations);
    registration.setMaxCorrespondenceDistance(
        params.icp_max_correspondence_distance);
    registration.setTransformationEpsilon(params.icp_transformation_epsilon);
    registration.setEuclideanFitnessEpsilon(
        params.icp_euclidean_fitness_epsilon);

    PointCloud aligned_cloud;
    registration.align(aligned_cloud, initial_transform);
    if (!registration.hasConverged()) {
      error_message = "ICP registration did not converge.";
      return false;
    }
    const Eigen::Matrix4f candidate = registration.getFinalTransformation();
    if (!IsValidHomogeneousTransform(candidate)) {
      error_message = "ICP registration returned an invalid matrix.";
      return false;
    }
    transform = candidate;
    return true;
  } catch (const std::exception& exception) {
    error_message = std::string("ICP registration failed: ") + exception.what();
    return false;
  } catch (...) {
    error_message = "ICP registration failed with an unknown error.";
    return false;
  }
}

bool PCLPointCloudRegistrationSkill::EvaluateRegistration(
    const CloudConstPtr& source_cloud,
    const CloudConstPtr& target_cloud,
    const Eigen::Matrix4f& transform,
    float max_correspondence_distance,
    double& fitness_score,
    double& rmse,
    std::string& error_message) {
  error_message.clear();
  if (!source_cloud || source_cloud->empty() || !target_cloud ||
      target_cloud->empty()) {
    error_message = "Evaluation inputs are empty.";
    return false;
  }
  if (!IsValidHomogeneousTransform(transform) ||
      !IsFinitePositive(max_correspondence_distance)) {
    error_message = "Evaluation matrix or distance threshold is invalid.";
    return false;
  }
  try {
    CloudPtr transformed_source;
    if (!TransformSourceCloud(source_cloud, transform, transformed_source,
                              error_message)) {
      return false;
    }

    pcl::KdTreeFLANN<PointType> search_tree;
    search_tree.setInputCloud(target_cloud);
    const float maximum_squared_distance =
        max_correspondence_distance * max_correspondence_distance;
    double squared_distance_sum = 0.0;
    std::size_t correspondence_count = 0;
    std::vector<int> neighbor_indices(1);
    std::vector<float> neighbor_squared_distances(1);

    for (PointCloud::const_iterator iterator = transformed_source->begin();
         iterator != transformed_source->end(); ++iterator) {
      if (search_tree.nearestKSearch(*iterator, 1, neighbor_indices,
                                     neighbor_squared_distances) > 0 &&
          neighbor_squared_distances[0] <= maximum_squared_distance) {
        squared_distance_sum += neighbor_squared_distances[0];
        ++correspondence_count;
      }
    }
    if (correspondence_count == 0) {
      error_message =
          "Registration evaluation found no valid correspondences.";
      return false;
    }

    fitness_score = squared_distance_sum /
                    static_cast<double>(correspondence_count);
    rmse = std::sqrt(fitness_score);
    if (!IsFiniteNonNegative(fitness_score) ||
        !IsFiniteNonNegative(rmse)) {
      error_message = "Registration evaluation returned invalid metrics.";
      return false;
    }
    return true;
  } catch (const std::exception& exception) {
    error_message = std::string("Registration evaluation failed: ") +
                    exception.what();
    return false;
  } catch (...) {
    error_message = "Registration evaluation failed with an unknown error.";
    return false;
  }
}

bool PCLPointCloudRegistrationSkill::TransformSourceCloud(
    const CloudConstPtr& source_cloud,
    const Eigen::Matrix4f& transform,
    CloudPtr& aligned_cloud,
    std::string& error_message) {
  error_message.clear();
  if (!source_cloud || source_cloud->empty()) {
    error_message = "Source cloud is empty.";
    return false;
  }
  if (!IsValidHomogeneousTransform(transform)) {
    error_message = "Source transformation is invalid.";
    return false;
  }
  try {
    CloudPtr transformed_cloud(new PointCloud());
    pcl::transformPointCloud(*source_cloud, *transformed_cloud, transform);
    if (transformed_cloud->empty()) {
      error_message = "Transformed source cloud is empty.";
      return false;
    }
    aligned_cloud = transformed_cloud;
    return true;
  } catch (const std::exception& exception) {
    error_message = std::string("Source cloud transformation failed: ") +
                    exception.what();
    return false;
  } catch (...) {
    error_message =
        "Source cloud transformation failed with an unknown error.";
    return false;
  }
}

bool PCLPointCloudRegistrationSkill::UsesCoarseRegistration(
    RegistrationMode mode) {
  return mode == RegistrationMode::kCoarseOnly ||
         mode == RegistrationMode::kCoarseAndFine;
}

bool PCLPointCloudRegistrationSkill::UsesFineRegistration(
    RegistrationMode mode) {
  return mode == RegistrationMode::kFineOnly ||
         mode == RegistrationMode::kCoarseAndFine;
}

bool PCLPointCloudRegistrationSkill::IsFinitePositive(double value) {
  return std::isfinite(value) && value > 0.0;
}

bool PCLPointCloudRegistrationSkill::IsFiniteNonNegative(double value) {
  return std::isfinite(value) && value >= 0.0;
}

bool PCLPointCloudRegistrationSkill::IsValidHomogeneousTransform(
    const Eigen::Matrix4f& transform) {
  const float tolerance = 1e-4f;
  return transform.allFinite() &&
         std::fabs(transform(3, 0)) <= tolerance &&
         std::fabs(transform(3, 1)) <= tolerance &&
         std::fabs(transform(3, 2)) <= tolerance &&
         std::fabs(transform(3, 3) - 1.0f) <= tolerance;
}

bool PCLPointCloudRegistrationSkill::AreNormalsFinite(
    const NormalCloud& normals) {
  if (normals.empty()) {
    return false;
  }
  for (NormalCloud::const_iterator iterator = normals.begin();
       iterator != normals.end(); ++iterator) {
    if (!std::isfinite(static_cast<double>(iterator->normal_x)) ||
        !std::isfinite(static_cast<double>(iterator->normal_y)) ||
        !std::isfinite(static_cast<double>(iterator->normal_z))) {
      return false;
    }
  }
  return true;
}

bool PCLPointCloudRegistrationSkill::AreFeaturesFinite(
    const FeatureCloud& features) {
  if (features.empty()) {
    return false;
  }
  for (FeatureCloud::const_iterator iterator = features.begin();
       iterator != features.end(); ++iterator) {
    for (int index = 0; index < 33; ++index) {
      if (!std::isfinite(
              static_cast<double>(iterator->histogram[index]))) {
        return false;
      }
    }
  }
  return true;
}

bool PCLPointCloudRegistrationSkill::GetLowercaseExtension(
    const std::string& path,
    std::string& extension) {
  const std::string::size_type dot_position = path.find_last_of('.');
  if (dot_position == std::string::npos) {
    extension.clear();
    return false;
  }
  extension = path.substr(dot_position);
  for (std::string::iterator iterator = extension.begin();
       iterator != extension.end(); ++iterator) {
    *iterator = static_cast<char>(
        std::tolower(static_cast<unsigned char>(*iterator)));
  }
  return true;
}

bool PCLPointCloudRegistrationSkill::SetFailure(
    int error_code,
    const std::string& message,
    RegistrationSkillResult& result,
    std::string& error_message) {
  result = RegistrationSkillResult();
  result.error_code = error_code;
  result.message = message.empty() ? "Registration failed." : message;
  error_message = result.message;
  return false;
}

}  // namespace pcl_registration_skill
