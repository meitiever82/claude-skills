#include "pcl_point_cloud_registration_skill.h"

#include <iostream>
#include <string>

int main() {
  typedef pcl_registration_skill::PCLPointCloudRegistrationSkill
      RegistrationSkill;

  const std::string source_path = "res/source.pcd";
  const std::string target_path = "res/target.pcd";
  const std::string output_path = "out/aligned_source.pcd";
  RegistrationSkill::RegistrationSkillParams params;
  RegistrationSkill::RegistrationSkillResult result;
  std::string error_message;

  if (!RegistrationSkill::RunFromFiles(source_path, target_path, output_path,
                                       params, result, error_message)) {
    std::cerr << "ERROR: " << error_message << std::endl;
    return 1;
  }

  std::cout << "Fitness score: " << result.fitness_score << std::endl;
  std::cout << "RMSE: " << result.rmse << std::endl;
  std::cout << "Source-to-target transformation:\n"
            << result.transform << std::endl;
  return 0;
}
