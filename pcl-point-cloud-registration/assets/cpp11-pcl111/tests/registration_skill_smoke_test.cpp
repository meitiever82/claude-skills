#include "pcl_point_cloud_registration_skill.h"

#include <cmath>
#include <iostream>
#include <string>

namespace {

typedef pcl_registration_skill::PCLPointCloudRegistrationSkill
    RegistrationSkill;
typedef RegistrationSkill::PointCloud PointCloud;
typedef RegistrationSkill::CloudPtr CloudPtr;
typedef RegistrationSkill::RegistrationMode RegistrationMode;
typedef RegistrationSkill::RegistrationSkillParams RegistrationSkillParams;
typedef RegistrationSkill::RegistrationSkillResult RegistrationSkillResult;

int Check(bool condition, const std::string& failure_message) {
  if (!condition) {
    std::cerr << failure_message << std::endl;
    return 1;
  }
  return 0;
}

CloudPtr CreateVolumeCloud() {
  CloudPtr cloud(new PointCloud());
  for (int x = 0; x < 6; ++x) {
    for (int y = 0; y < 6; ++y) {
      for (int z = 0; z < 6; ++z) {
        cloud->push_back(pcl::PointXYZ(0.05f * x, 0.05f * y, 0.05f * z));
      }
    }
  }
  return cloud;
}

CloudPtr CreateFeatureCloud() {
  CloudPtr cloud(new PointCloud());
  for (int x = 0; x < 20; ++x) {
    for (int y = 0; y < 20; ++y) {
      const float point_x = 0.02f * x;
      const float point_y = 0.02f * y;
      const float point_z =
          0.03f * std::sin(0.45f * x) +
          0.02f * std::cos(0.31f * y) + 0.0003f * x * y;
      cloud->push_back(pcl::PointXYZ(point_x, point_y, point_z));
    }
  }
  return cloud;
}

}  // namespace

int main() {
  RegistrationSkillParams params;
  RegistrationSkillResult result;
  std::string error_message;

  if (Check(!RegistrationSkill::RegisterFromFiles(
                "missing_source.pcd", "missing_target.ply", params, result,
                error_message) &&
                result.error_code == RegistrationSkill::kFileReadFailure,
            "Missing files did not return error code 1.")) {
    return 1;
  }

  CloudPtr empty_cloud(new PointCloud());
  if (Check(!RegistrationSkill::RegisterFromClouds(
                empty_cloud, empty_cloud, params, result, error_message) &&
                result.error_code == RegistrationSkill::kEmptyPointCloud,
            "Empty clouds did not return error code 2.")) {
    return 1;
  }

  CloudPtr volume_cloud = CreateVolumeCloud();
  const std::size_t original_volume_size = volume_cloud->size();
  params.voxel_leaf_size = 0.0f;
  if (Check(!RegistrationSkill::RegisterFromClouds(
                volume_cloud, volume_cloud, params, result, error_message) &&
                result.error_code == RegistrationSkill::kInvalidParameter,
            "Invalid parameters did not return error code 3.")) {
    return 1;
  }

  params = RegistrationSkillParams();
  params.mode = RegistrationMode::kFineOnly;
  params.voxel_leaf_size = 0.02f;
  params.ransac_max_iterations = 0;
  params.output_aligned_cloud = false;
  if (Check(RegistrationSkill::RegisterFromClouds(
                volume_cloud, volume_cloud, params, result, error_message) &&
                result.success && result.error_code == RegistrationSkill::kSuccess,
            "Fine-only registration failed.")) {
    return 1;
  }
  if (Check(result.transform.allFinite() &&
                std::isfinite(result.fitness_score) &&
                std::isfinite(result.rmse) &&
                std::fabs(result.rmse * result.rmse -
                          result.fitness_score) < 1e-10,
            "Fine-only registration returned invalid metrics.")) {
    return 1;
  }
  if (Check(!result.source_aligned,
            "Disabled aligned output returned a point cloud.")) {
    return 1;
  }
  if (Check(volume_cloud->size() == original_volume_size,
            "Registration modified an input cloud.")) {
    return 1;
  }

  CloudPtr feature_cloud = CreateFeatureCloud();
  const std::size_t original_feature_size = feature_cloud->size();
  params = RegistrationSkillParams();
  params.mode = RegistrationMode::kCoarseOnly;
  params.voxel_leaf_size = 0.01f;
  params.normal_radius = 0.06f;
  params.fpfh_radius = 0.12f;
  params.ransac_min_sample_distance = 0.03f;
  params.ransac_correspondence_randomness = 1;
  params.ransac_max_correspondence_distance = 0.08f;
  params.evaluation_max_correspondence_distance = 0.08f;
  params.icp_max_iterations = 0;
  if (Check(RegistrationSkill::RegisterFromClouds(
                feature_cloud, feature_cloud, params, result,
                error_message) &&
                result.success && result.error_code == RegistrationSkill::kSuccess,
            "Coarse-only registration failed.")) {
    return 1;
  }
  if (Check(result.source_aligned &&
                result.source_aligned->size() == original_feature_size,
            "Coarse-only registration did not return the full-resolution cloud.")) {
    return 1;
  }

  params.mode = RegistrationMode::kCoarseAndFine;
  params.icp_max_iterations = 50;
  if (Check(RegistrationSkill::RegisterFromClouds(
                feature_cloud, feature_cloud, params, result,
                error_message) &&
                result.success && result.error_code == RegistrationSkill::kSuccess,
            "Coarse-and-fine registration failed.")) {
    return 1;
  }
  if (Check(result.transform.allFinite() &&
                std::isfinite(result.fitness_score) &&
                std::isfinite(result.rmse),
            "Coarse-and-fine registration returned invalid output.")) {
    return 1;
  }
  return 0;
}
