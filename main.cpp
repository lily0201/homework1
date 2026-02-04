#include <algorithm>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

enum class RobotType : int {
  kInfantry = 0,
  kEngineer = 1,
};

struct RobotLimits {
  int hp_max;
  int heat_max;
};

static RobotLimits GetLimits(RobotType type, int level) {
  if (type == RobotType::kEngineer) {
    return {300, 0};
  }

  switch (level) {
    case 1:
      return {100, 100};
    case 2:
      return {150, 200};
    case 3:
      return {250, 300};
    default:
      return {100, 100};
  }
}

class Robot {
 public:
  Robot(int team_id, int robot_id, RobotType type)
      : team_id_(team_id), robot_id_(robot_id), type_(type) {}

  virtual ~Robot() = default;

  int team_id() const { return team_id_; }
  int robot_id() const { return robot_id_; }
  RobotType type() const { return type_; }

  int hp() const { return hp_; }
  int hp_max() const { return hp_max_; }
  int heat() const { return heat_; }
  int heat_max() const { return heat_max_; }

  void set_hp(int value) { hp_ = value; }
  void set_heat(int value) { heat_ = value; }
  void set_hp_max(int value) { hp_max_ = value; }
  void set_heat_max(int value) { heat_max_ = value; }

  virtual bool IsInfantry() const = 0;
  virtual int level() const = 0;
  virtual void SetLevel(int level) = 0;

 private:
  int team_id_ = 0;
  int robot_id_ = 0;
  RobotType type_ = RobotType::kInfantry;
  int hp_ = 0;
  int hp_max_ = 0;
  int heat_ = 0;
  int heat_max_ = 0;
};

class InfantryRobot final : public Robot {
 public:
  InfantryRobot(int team_id, int robot_id, int level)
      : Robot(team_id, robot_id, RobotType::kInfantry), level_(level) {}

  bool IsInfantry() const override { return true; }
  int level() const override { return level_; }
  void SetLevel(int level) override { level_ = level; }

 private:
  int level_ = 1;
};

class EngineerRobot final : public Robot {
 public:
  EngineerRobot(int team_id, int robot_id)
      : Robot(team_id, robot_id, RobotType::kEngineer) {}

  bool IsInfantry() const override { return false; }
  int level() const override { return 0; }
  void SetLevel(int) override {}
};

class RobotManager {
 public:
  void AdvanceTime(int current_time) {
    if (last_time_ < 0) {
      last_time_ = current_time;
      return;
    }

    int dt = current_time - last_time_;
    if (dt <= 0) {
      last_time_ = current_time;
      return;
    }

    std::vector<std::shared_ptr<Robot>> survivors;
    survivors.reserve(alive_.size());

    for (const auto& robot : alive_) {
      int heat_before = robot->heat();
      int heat_after = heat_before - dt;
      if (heat_after < 0) {
        heat_after = 0;
      }

      int over_seconds = heat_before - robot->heat_max();
      if (over_seconds < 0) {
        over_seconds = 0;
      }

      int damage = over_seconds < dt ? over_seconds : dt;
      int hp_after = robot->hp() - damage;

      robot->set_heat(heat_after);
      robot->set_hp(hp_after);

      if (hp_after <= 0) {
        dead_.push_back(robot);
        std::cout << "D " << robot->team_id() << " " << robot->robot_id() << "\n";
      } else {
        survivors.push_back(robot);
      }
    }

    alive_ = std::move(survivors);
    last_time_ = current_time;
  }

  void CommandAdd(int team_id, int robot_id, RobotType type) {
    int dead_index = FindIndex(dead_, team_id, robot_id);
    if (dead_index >= 0) {
      auto robot = dead_[static_cast<size_t>(dead_index)];
      if (robot->type() != type) {
        return;
      }
      dead_.erase(dead_.begin() + dead_index);
      ReviveRobot(robot);
      alive_.push_back(robot);
      return;
    }

    if (FindIndex(alive_, team_id, robot_id) >= 0) {
      return;
    }

    auto robot = CreateRobot(team_id, robot_id, type);
    alive_.push_back(robot);
  }

  void CommandFire(int team_id, int robot_id, int damage) {
    int index = FindIndex(alive_, team_id, robot_id);
    if (index < 0) {
      return;
    }

    auto robot = alive_[static_cast<size_t>(index)];
    robot->set_hp(robot->hp() - damage);
    if (robot->hp() <= 0) {
      alive_.erase(alive_.begin() + index);
      dead_.push_back(robot);
      std::cout << "D " << robot->team_id() << " " << robot->robot_id() << "\n";
    }
  }

  void CommandHeat(int team_id, int robot_id, int add_heat) {
    int index = FindIndex(alive_, team_id, robot_id);
    if (index < 0) {
      return;
    }

    auto robot = alive_[static_cast<size_t>(index)];
    if (!robot->IsInfantry()) {
      return;
    }

    robot->set_heat(robot->heat() + add_heat);
  }

  void CommandUpgrade(int team_id, int robot_id, int target_level) {
    int index = FindIndex(alive_, team_id, robot_id);
    if (index < 0) {
      return;
    }

    auto robot = alive_[static_cast<size_t>(index)];
    if (!robot->IsInfantry()) {
      return;
    }

    if (target_level <= robot->level()) {
      return;
    }

    robot->SetLevel(target_level);
    RobotLimits limits = GetLimits(robot->type(), robot->level());
    robot->set_hp_max(limits.hp_max);
    robot->set_heat_max(limits.heat_max);
    robot->set_hp(limits.hp_max);
  }

 private:
  std::shared_ptr<Robot> CreateRobot(int team_id, int robot_id, RobotType type) {
    if (type == RobotType::kEngineer) {
      auto robot = std::make_shared<EngineerRobot>(team_id, robot_id);
      RobotLimits limits = GetLimits(type, 0);
      robot->set_hp_max(limits.hp_max);
      robot->set_heat_max(limits.heat_max);
      robot->set_hp(limits.hp_max);
      robot->set_heat(0);
      return robot;
    }

    auto robot = std::make_shared<InfantryRobot>(team_id, robot_id, 1);
    RobotLimits limits = GetLimits(type, 1);
    robot->set_hp_max(limits.hp_max);
    robot->set_heat_max(limits.heat_max);
    robot->set_hp(limits.hp_max);
    robot->set_heat(0);
    return robot;
  }

  void ReviveRobot(const std::shared_ptr<Robot>& robot) {
    RobotLimits limits = GetLimits(robot->type(), robot->level());
    robot->set_hp_max(limits.hp_max);
    robot->set_heat_max(limits.heat_max);
    robot->set_hp(limits.hp_max);
    robot->set_heat(0);
  }

  int FindIndex(const std::vector<std::shared_ptr<Robot>>& list,
                int team_id,
                int robot_id) const {
    for (size_t i = 0; i < list.size(); ++i) {
      if (list[i]->team_id() == team_id && list[i]->robot_id() == robot_id) {
        return static_cast<int>(i);
      }
    }
    return -1;
  }

  std::vector<std::shared_ptr<Robot>> alive_;
  std::vector<std::shared_ptr<Robot>> dead_;
  int last_time_ = -1;
};

int main() {
  std::ios::sync_with_stdio(false);
  std::cin.tie(nullptr);

  int n = 0;
  if (!(std::cin >> n)) {
    return 0;
  }

  RobotManager manager;
  for (int i = 0; i < n; ++i) {
    int time = 0;
    char cmd = '\0';
    int p1 = 0;
    int p2 = 0;
    int p3 = 0;
    if (!(std::cin >> time >> cmd >> p1 >> p2 >> p3)) {
      break;
    }

    manager.AdvanceTime(time);

    switch (cmd) {
      case 'A': {
        RobotType type = p3 == 0 ? RobotType::kInfantry : RobotType::kEngineer;
        manager.CommandAdd(p1, p2, type);
        break;
      }
      case 'F':
        manager.CommandFire(p1, p2, p3);
        break;
      case 'H':
        manager.CommandHeat(p1, p2, p3);
        break;
      case 'U':
        manager.CommandUpgrade(p1, p2, p3);
        break;
      default:
        break;
    }
  }

  return 0;
}
