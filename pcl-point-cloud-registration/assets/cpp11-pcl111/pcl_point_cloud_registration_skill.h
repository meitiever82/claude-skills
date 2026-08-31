#ifndef PCL_POINT_CLOUD_REGISTRATION_SKILL_H_
#define PCL_POINT_CLOUD_REGISTRATION_SKILL_H_

#include <Eigen/Core>

#include <pcl/features/fpfh.h>
#include <pcl/point_cloud.h>
#include <pcl/point_types.h>

#include <string>

namespace pcl_registration_skill {

/**
 * @brief Provides a static C++11 point cloud registration pipeline for PCL 1.11.1.
 */
class PCLPointCloudRegistrationSkill {
 public:
  typedef pcl::PointXYZ PointType;
  typedef pcl::PointCloud<PointType> PointCloud;
  typedef PointCloud::Ptr CloudPtr;
  typedef PointCloud::ConstPtr CloudConstPtr;
  typedef pcl::PointCloud<pcl::Normal> NormalCloud;
  typedef NormalCloud::Ptr NormalCloudPtr;
  typedef pcl::PointCloud<pcl::FPFHSignature33> FeatureCloud;
  typedef FeatureCloud::Ptr FeatureCloudPtr;

  /** @brief Selects the registration stages executed by the pipeline. */
  enum class RegistrationMode {
    kCoarseOnly = 0,
    kFineOnly = 1,
    kCoarseAndFine = 2
  };

  /** @brief Defines stable error codes returned by all high-level operations. */
  enum RegistrationErrorCode {
    kSuccess = 0,
    kFileReadFailure = 1,
    kEmptyPointCloud = 2,
    kInvalidParameter = 3,
    kCoarseRegistrationFailure = 4,
    kIcpRegistrationFailure = 5
  };

  /** @brief Stores all configurable registration parameters. */
  struct RegistrationSkillParams {
    /** Type: RegistrationMode. Default: kCoarseAndFine. Constraint: valid enum value. */
    RegistrationMode mode;
    /** Type: float. Default: 0.05f. Constraint: finite and greater than zero. */
    float voxel_leaf_size;
    /** Type: float. Default: 0.10f. Constraint: finite and greater than zero for coarse registration. */
    float normal_radius;
    /** Type: float. Default: 0.25f. Constraint: finite and greater than normal_radius for coarse registration. */
    float fpfh_radius;
    /** Type: int. Default: 3. Constraint: at least 3 for coarse registration. */
    int ransac_number_of_samples;
    /** Type: float. Default: 0.05f. Constraint: finite and greater than zero for coarse registration. */
    float ransac_min_sample_distance;
    /** Type: int. Default: 5. Constraint: greater than zero for coarse registration. */
    int ransac_correspondence_randomness;
    /** Type: float. Default: 0.15f. Constraint: finite and greater than zero for coarse registration. */
    float ransac_max_correspondence_distance;
    /** Type: int. Default: 500. Constraint: greater than zero for coarse registration. */
    int ransac_max_iterations;
    /** Type: float. Default: 0.10f. Constraint: finite and greater than zero for fine registration. */
    float icp_max_correspondence_distance;
    /** Type: int. Default: 50. Constraint: greater than zero for fine registration. */
    int icp_max_iterations;
    /** Type: double. Default: 1e-8. Constraint: finite and nonnegative for fine registration. */
    double icp_transformation_epsilon;
    /** Type: double. Default: 1e-6. Constraint: finite and nonnegative for fine registration. */
    double icp_euclidean_fitness_epsilon;
    /** Type: float. Default: 0.10f. Constraint: finite and greater than zero. */
    float evaluation_max_correspondence_distance;
    /** Type: bool. Default: true. Constraint: true or false. */
    bool output_aligned_cloud;

    /** @brief Initializes every parameter with its documented default value. */
    RegistrationSkillParams();
  };

  /** @brief Stores the complete outcome of a registration request. */
  struct RegistrationSkillResult {
    /** True only when every requested stage and final evaluation succeed. */
    bool success;
    /** Stable error code in the inclusive range [0, 5]. */
    int error_code;
    /** Source-to-target 4x4 homogeneous transformation matrix. */
    Eigen::Matrix4f transform;
    /** Mean squared nearest-neighbor distance for accepted correspondences. */
    double fitness_score;
    /** Root mean squared nearest-neighbor distance. */
    double rmse;
    /** Full-resolution aligned source cloud, or null when output is disabled. */
    pcl::PointCloud<pcl::PointXYZ>::Ptr source_aligned;
    /** English success or failure description. */
    std::string message;

    /** @brief Initializes a deterministic failure-safe result. */
    RegistrationSkillResult();
  };

  /**
   * @brief Runs file registration and optionally saves the aligned source cloud.
   * @param[in] source_path PCD or PLY path of the source cloud.
   * @param[in] target_path PCD or PLY path of the target cloud.
   * @param[in] output_path PCD or PLY output path, or an empty string to skip saving.
   * @param[in] params Registration parameters.
   * @param[out] result Complete registration result.
   * @param[out] error_message Error description when the operation fails.
   * @return True on success; otherwise false.
   */
  static bool RunFromFiles(const std::string& source_path,
                           const std::string& target_path,
                           const std::string& output_path,
                           const RegistrationSkillParams& params,
                           RegistrationSkillResult& result,
                           std::string& error_message);

  /**
   * @brief Registers a source cloud file to a target cloud file.
   * @param[in] source_path PCD or PLY path of the source cloud.
   * @param[in] target_path PCD or PLY path of the target cloud.
   * @param[in] params Registration parameters.
   * @param[out] result Complete registration result.
   * @param[out] error_message Error description when registration fails.
   * @return True on success; otherwise false.
   */
  static bool RegisterFromFiles(const std::string& source_path,
                                const std::string& target_path,
                                const RegistrationSkillParams& params,
                                RegistrationSkillResult& result,
                                std::string& error_message);

  /**
   * @brief Registers an in-memory source cloud to an in-memory target cloud.
   * @param[in] source_cloud Source cloud that remains unmodified.
   * @param[in] target_cloud Target cloud that remains unmodified.
   * @param[in] params Registration parameters.
   * @param[out] result Complete registration result.
   * @param[out] error_message Error description when registration fails.
   * @return True on success; otherwise false.
   */
  static bool RegisterFromClouds(const CloudConstPtr& source_cloud,
                                 const CloudConstPtr& target_cloud,
                                 const RegistrationSkillParams& params,
                                 RegistrationSkillResult& result,
                                 std::string& error_message);

  /**
   * @brief Validates mode-specific registration parameters.
   * @param[in] params Registration parameters to validate.
   * @param[out] error_message Description of the first invalid parameter.
   * @return True when all active parameters are valid; otherwise false.
   */
  static bool ValidateParameters(const RegistrationSkillParams& params,
                                 std::string& error_message);

  /**
   * @brief Loads a point cloud from a PCD or PLY file.
   * @param[in] input_path Full path of the input cloud file.
   * @param[out] output_cloud Loaded point cloud data.
   * @param[out] error_message Error description when loading fails.
   * @return True on success; otherwise false.
   */
  static bool LoadPointCloud(const std::string& input_path,
                             CloudPtr& output_cloud,
                             std::string& error_message);

  /**
   * @brief Saves a point cloud to a PCD or PLY file.
   * @param[in] output_path Full path of the output cloud file.
   * @param[in] cloud Point cloud to save.
   * @param[out] error_message Error description when saving fails.
   * @return True on success; otherwise false.
   */
  static bool SavePointCloud(const std::string& output_path,
                             const CloudConstPtr& cloud,
                             std::string& error_message);

  /**
   * @brief Removes NaN and infinite points without modifying the input cloud.
   * @param[in] input_cloud Input point cloud.
   * @param[out] output_cloud Point cloud containing only finite points.
   * @param[out] error_message Error description when cleaning fails.
   * @return True on success; otherwise false.
   */
  static bool RemoveInvalidPoints(const CloudConstPtr& input_cloud,
                                  CloudPtr& output_cloud,
                                  std::string& error_message);

  /**
   * @brief Downsamples a point cloud with a voxel grid filter.
   * @param[in] input_cloud Finite input point cloud.
   * @param[in] voxel_leaf_size Positive voxel edge length.
   * @param[out] output_cloud Downsampled point cloud.
   * @param[out] error_message Error description when filtering fails.
   * @return True on success; otherwise false.
   */
  static bool DownsamplePointCloud(const CloudConstPtr& input_cloud,
                                   float voxel_leaf_size,
                                   CloudPtr& output_cloud,
                                   std::string& error_message);

  /**
   * @brief Estimates finite surface normals for a point cloud.
   * @param[in] input_cloud Input point cloud.
   * @param[in] normal_radius Positive normal search radius.
   * @param[out] output_normals Estimated normal cloud.
   * @param[out] error_message Error description when estimation fails.
   * @return True on success; otherwise false.
   */
  static bool EstimateNormals(const CloudConstPtr& input_cloud,
                              float normal_radius,
                              NormalCloudPtr& output_normals,
                              std::string& error_message);

  /**
   * @brief Computes finite FPFH descriptors for a point cloud.
   * @param[in] input_cloud Input point cloud.
   * @param[in] input_normals Surface normals matching the input cloud.
   * @param[in] feature_radius Positive FPFH search radius.
   * @param[out] output_features Computed FPFH descriptors.
   * @param[out] error_message Error description when computation fails.
   * @return True on success; otherwise false.
   */
  static bool ComputeFpfhFeatures(const CloudConstPtr& input_cloud,
                                  const NormalCloudPtr& input_normals,
                                  float feature_radius,
                                  FeatureCloudPtr& output_features,
                                  std::string& error_message);

  /**
   * @brief Performs feature-based coarse registration.
   * @param[in] source_cloud Downsampled source cloud.
   * @param[in] target_cloud Downsampled target cloud.
   * @param[in] source_features Source FPFH descriptors.
   * @param[in] target_features Target FPFH descriptors.
   * @param[in] params Registration parameters.
   * @param[out] transform Source-to-target coarse transformation.
   * @param[out] error_message Error description when registration fails.
   * @return True on success; otherwise false.
   */
  static bool PerformCoarseRegistration(
      const CloudConstPtr& source_cloud,
      const CloudConstPtr& target_cloud,
      const FeatureCloudPtr& source_features,
      const FeatureCloudPtr& target_features,
      const RegistrationSkillParams& params,
      Eigen::Matrix4f& transform,
      std::string& error_message);

  /**
   * @brief Performs ICP fine registration with an initial transformation.
   * @param[in] source_cloud Downsampled source cloud.
   * @param[in] target_cloud Downsampled target cloud.
   * @param[in] params Registration parameters.
   * @param[in] initial_transform Source-to-target initial transformation.
   * @param[out] transform Final source-to-target transformation.
   * @param[out] error_message Error description when registration fails.
   * @return True on success; otherwise false.
   */
  static bool PerformFineRegistration(
      const CloudConstPtr& source_cloud,
      const CloudConstPtr& target_cloud,
      const RegistrationSkillParams& params,
      const Eigen::Matrix4f& initial_transform,
      Eigen::Matrix4f& transform,
      std::string& error_message);

  /**
   * @brief Evaluates a transformation with thresholded nearest-neighbor distances.
   * @param[in] source_cloud Source cloud before transformation.
   * @param[in] target_cloud Target cloud.
   * @param[in] transform Source-to-target transformation to evaluate.
   * @param[in] max_correspondence_distance Maximum accepted correspondence distance.
   * @param[out] fitness_score Mean squared distance of accepted correspondences.
   * @param[out] rmse Root mean squared distance of accepted correspondences.
   * @param[out] error_message Error description when evaluation fails.
   * @return True on success; otherwise false.
   */
  static bool EvaluateRegistration(
      const CloudConstPtr& source_cloud,
      const CloudConstPtr& target_cloud,
      const Eigen::Matrix4f& transform,
      float max_correspondence_distance,
      double& fitness_score,
      double& rmse,
      std::string& error_message);

  /**
   * @brief Applies a source-to-target transformation to a point cloud.
   * @param[in] source_cloud Source point cloud.
   * @param[in] transform Source-to-target 4x4 homogeneous transformation.
   * @param[out] aligned_cloud Transformed source point cloud.
   * @param[out] error_message Error description when transformation fails.
   * @return True on success; otherwise false.
   */
  static bool TransformSourceCloud(const CloudConstPtr& source_cloud,
                                   const Eigen::Matrix4f& transform,
                                   CloudPtr& aligned_cloud,
                                   std::string& error_message);

 private:
  PCLPointCloudRegistrationSkill() = delete;

  /**
   * @brief Reports whether a mode contains the coarse registration stage.
   * @param[in] mode Registration mode to inspect.
   * @return True when coarse registration is active; otherwise false.
   */
  static bool UsesCoarseRegistration(RegistrationMode mode);

  /**
   * @brief Reports whether a mode contains the fine registration stage.
   * @param[in] mode Registration mode to inspect.
   * @return True when fine registration is active; otherwise false.
   */
  static bool UsesFineRegistration(RegistrationMode mode);

  /**
   * @brief Reports whether a floating-point value is finite and positive.
   * @param[in] value Floating-point value to inspect.
   * @return True when the value is finite and greater than zero.
   */
  static bool IsFinitePositive(double value);

  /**
   * @brief Reports whether a floating-point value is finite and nonnegative.
   * @param[in] value Floating-point value to inspect.
   * @return True when the value is finite and not less than zero.
   */
  static bool IsFiniteNonNegative(double value);

  /**
   * @brief Reports whether a matrix is a finite 4x4 homogeneous transformation.
   * @param[in] transform Transformation matrix to inspect.
   * @return True when all entries are finite and the homogeneous row is valid.
   */
  static bool IsValidHomogeneousTransform(const Eigen::Matrix4f& transform);

  /**
   * @brief Reports whether every normal vector is finite.
   * @param[in] normals Normal cloud to inspect.
   * @return True when the cloud is nonempty and all normal vectors are finite.
   */
  static bool AreNormalsFinite(const NormalCloud& normals);

  /**
   * @brief Reports whether every FPFH histogram value is finite.
   * @param[in] features Feature cloud to inspect.
   * @return True when the cloud is nonempty and all descriptors are finite.
   */
  static bool AreFeaturesFinite(const FeatureCloud& features);

  /**
   * @brief Extracts a lowercase filename extension.
   * @param[in] path File path to inspect.
   * @param[out] extension Lowercase extension including the leading dot.
   * @return True when an extension is present; otherwise false.
   */
  static bool GetLowercaseExtension(const std::string& path,
                                    std::string& extension);

  /**
   * @brief Populates a deterministic failure result and public error message.
   * @param[in] error_code Stable failure code.
   * @param[in] message Nonempty English failure description.
   * @param[out] result Failure result to populate.
   * @param[out] error_message Public failure description.
   * @return Always false.
   */
  static bool SetFailure(int error_code,
                         const std::string& message,
                         RegistrationSkillResult& result,
                         std::string& error_message);
};

}  // namespace pcl_registration_skill

#endif  // PCL_POINT_CLOUD_REGISTRATION_SKILL_H_
