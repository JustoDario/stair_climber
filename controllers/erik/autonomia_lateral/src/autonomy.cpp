// erik/autonomia_lateral (categoría autonomia, TORNEO.md): rodea el tubo desplazándose DE LADO (sin girar) y sube.
//  1. SENSE: con el robot quieto, mira el tubo con la visión (/vision/obstacle/angle) y elige el lado contrario a él;
//  2. SIDE: gatea de lado (cmd_vel.linear.y, side_left/side_right del gait de esta carpeta) lo justo para que la
//     pierna del lado del tubo pase por fuera (distancia por tiempo: velocidad lateral calibrada en Gazebo);
//  3. como erik/subida_rapida: gatea hasta la contrahuella mirando /front_distance, empuja para cuadrarse y manda el
//     emote de subida re-temporizado de climb_178; entre peldaños, un giro corto a la derecha en lazo abierto.
// Contrato: /stair_climber/start y /stair_climber/stop (std_srvs/Trigger), estado en
// /stair_climber/controller_state (std_msgs/String).
#include <chrono>
#include <algorithm>
#include <cmath>
#include <vector>
#include <memory>
#include <string>

#include "geometry_msgs/msg/twist.hpp"
#include "lsrc_interfaces/action/execute_emote.hpp"
#include "rclcpp/rclcpp.hpp"
#include "rclcpp_action/rclcpp_action.hpp"
#include "sensor_msgs/msg/range.hpp"
#include "std_msgs/msg/float64.hpp"
#include "std_msgs/msg/string.hpp"
#include "std_srvs/srv/trigger.hpp"

using ExecuteEmote = lsrc_interfaces::action::ExecuteEmote;
using GoalHandle = rclcpp_action::ClientGoalHandle<ExecuteEmote>;
using namespace std::chrono_literals;

class Climb : public rclcpp::Node
{
public:
  Climb()
  : Node("erik_autonomia_lateral_autonomy")
  {
    emote_ = declare_parameter<std::string>("climb_emote", "erik_climb_x07");
    steps_ = declare_parameter<int>("steps", 3);
    approach_speed_ = declare_parameter<double>("approach_speed", 0.5);     // cmd_vel.linear.x (0.5 = gait nominal)
    stop_distance_ = declare_parameter<double>("stop_distance_m", 0.05);   // para de gatear por debajo de esto
    approach_max_s_ = declare_parameter<double>("approach_max_s", 30.0);   // si el sensor no ve nada, sube igual
    settle_s_ = declare_parameter<double>("settle_s", 0.8);                // tras parar, antes del emote
    close_count_ = declare_parameter<int>("close_readings", 2);            // lecturas seguidas por debajo
    // Vigilante: si gateando la distancia no baja 1.5 cm en stall_s, para kick_s y vuelve a andar. En Gazebo, tras
    // reiniciar la simulación, el KT recibió tarde el robot_description y el gateo ignoró /cmd_vel 30 s; al parar,
    // el FTG pasa a standby y el pipeline arranca de nuevo.
    stall_s_ = declare_parameter<double>("stall_s", 8.0);
    kick_s_ = declare_parameter<double>("kick_s", 1.0);
    push_s_ = declare_parameter<double>("push_s", 1.0);                    // sigue gateando contra la contrahuella
    // Tras cada subida el robot queda girado a la izquierda (≈ +10-12° en Gazebo, por el empuje final del emote):
    // un giro a la derecha en lazo abierto antes de la siguiente aproximación (0 = no girar).
    turn_s_ = declare_parameter<double>("turn_after_climb_s", 0.0);
    turn_speed_ = declare_parameter<double>("turn_speed", -1.0);           // cmd_vel.angular.z (< 0 = derecha)

    // Rodeo del tubo
    side_ = declare_parameter<std::string>("side", "auto");                // auto | left | right
    default_side_ = declare_parameter<std::string>("default_side", "right");  // tubo centrado o sin ver
    sense_s_ = declare_parameter<double>("sense_s", 2.0);
    // Del tubo a base_link en x (robot a 20 cm, tubo centrado en el hueco).
    tube_x_ = declare_parameter<double>("tube_x_m", 0.158);
    clearance_ = declare_parameter<double>("clearance_m", 0.29);  // |y robot - y tubo| para que la pierna pase
    side_min_ = declare_parameter<double>("side_min_m", 0.15);
    side_cmd_ = declare_parameter<double>("side_cmd", 1.0);       // |cmd_vel.linear.y|
    side_speed_ = declare_parameter<double>("side_speed_mps", 0.010);  // calibrado en Gazebo con side_cmd
    centre_deg_ = declare_parameter<double>("centre_deg", 4.0);
    // Al ir de lado el robot se tuerce hacia el lado al que va (≈ 40°/m en Gazebo, más si resbala): giro en lazo
    // abierto hacia el otro lado al acabar, proporcional a lo recorrido.
    side_turn_s_per_m_ = declare_parameter<double>("side_turn_s_per_m", 9.0);   // |ángulo| menor = tubo centrado
    obstacle_sub_ = create_subscription<std_msgs::msg::Float64>("/vision/obstacle/angle", 10,
        [this](const std_msgs::msg::Float64 & m) {if (phase_ == Phase::SENSE) {samples_.push_back(m.data);}});

    client_ = rclcpp_action::create_client<ExecuteEmote>(this, "/stair_climber/execute_emote");
    cmd_pub_ = create_publisher<geometry_msgs::msg::Twist>("/cmd_vel", 10);
    state_pub_ = create_publisher<std_msgs::msg::String>("/stair_climber/controller_state", 10);
    range_sub_ = create_subscription<sensor_msgs::msg::Range>("/front_distance", rclcpp::SensorDataQoS(),
        [this](sensor_msgs::msg::Range::ConstSharedPtr m) {
          last_range_ = m->range;   // -inf = más cerca que min_range, +inf = sin eco
          ++range_msgs_;
        });
    start_srv_ = create_service<std_srvs::srv::Trigger>("/stair_climber/start",
        [this](const std::shared_ptr<std_srvs::srv::Trigger::Request>,
        std::shared_ptr<std_srvs::srv::Trigger::Response> res) {
          if (phase_ != Phase::IDLE && phase_ != Phase::DONE) {
            res->success = false; res->message = "already running"; return;
          }
          if (!client_->action_server_is_ready()) {res->success = false; res->message = "no emote server"; return;}
          done_ = 0;
          res->success = true;
          res->message = "avoiding the tube and climbing " + std::to_string(steps_) + " steps";
          samples_.clear();
          phase_ = Phase::SENSE;
          phase_start_ = now();
          set_state("SENSE");
        });
    stop_srv_ = create_service<std_srvs::srv::Trigger>("/stair_climber/stop",
        [this](const std::shared_ptr<std_srvs::srv::Trigger::Request>,
        std::shared_ptr<std_srvs::srv::Trigger::Response> res) {
          phase_ = Phase::IDLE;
          publish_twist(0.0);
          if (goal_) {client_->async_cancel_goal(goal_);}
          set_state("STOPPED");
          res->success = true;
        });
    timer_ = rclcpp::create_timer(this, get_clock(), 100ms, [this]() {tick();});
    set_state("IDLE");
  }

private:
  enum class Phase {IDLE, KICK, SENSE, SIDE, SIDE_TURN, TURN, APPROACH, PUSH, SETTLE, CLIMB, DONE};

  void set_state(const std::string & s)
  {
    std_msgs::msg::String msg;
    msg.data = s;
    state_pub_->publish(msg);
    RCLCPP_INFO(get_logger(), "%s", s.c_str());
  }

  void publish_twist(double vx, double wz = 0.0, double vy = 0.0)
  {
    geometry_msgs::msg::Twist t;
    t.linear.x = vx;
    t.linear.y = vy;
    t.angular.z = wz;
    cmd_pub_->publish(t);
  }

  double elapsed() const {return (now() - phase_start_).seconds();}

  void begin_approach()
  {
    phase_ = Phase::APPROACH;
    phase_start_ = now();
    progress_time_ = now();
    best_range_ = std::numeric_limits<double>::infinity();
    close_ = 0;
    set_state("APPROACH " + std::to_string(done_ + 1) + "/" + std::to_string(steps_));
  }

  void tick()
  {
    switch (phase_) {
      case Phase::SENSE:
        if (elapsed() >= sense_s_) {plan_side();}
        break;
      case Phase::SIDE:
        if (elapsed() >= side_time_) {
          publish_twist(0.0);
          phase_ = Phase::SIDE_TURN;
          phase_start_ = now();
        } else {
          publish_twist(0.0, 0.0, side_sign_ * side_cmd_);
        }
        break;
      case Phase::SIDE_TURN:
        if (elapsed() >= side_turn_s_per_m_ * side_dist_) {
          publish_twist(0.0);
          begin_approach();
        } else {
          publish_twist(0.0, side_sign_ > 0 ? -std::abs(turn_speed_) : std::abs(turn_speed_));
        }
        break;
      case Phase::TURN:
        if (elapsed() >= turn_s_) {
          publish_twist(0.0);
          begin_approach();
        } else {
          publish_twist(0.0, turn_speed_);
        }
        break;
      case Phase::APPROACH: {
          const bool near = std::isinf(last_range_) ? last_range_ < 0 : last_range_ < stop_distance_;
          close_ = near ? close_ + 1 : 0;
          if (std::isfinite(last_range_) && last_range_ < best_range_ - 0.015) {
            best_range_ = last_range_;
            progress_time_ = now();
          } else if (std::isinf(best_range_) && std::isfinite(last_range_)) {
            best_range_ = last_range_;
          }
          if (close_ < close_count_ && elapsed() <= approach_max_s_ &&
            (now() - progress_time_).seconds() > stall_s_)
          {
            RCLCPP_WARN(get_logger(), "approach %d: no progress in %.1f s (front_distance %.3f m): stop and retry",
              done_ + 1, stall_s_, last_range_);
            publish_twist(0.0);
            phase_ = Phase::KICK;
            kick_start_ = now();
            break;
          }
          if (close_ >= close_count_ || elapsed() > approach_max_s_) {
            RCLCPP_INFO(get_logger(), "approach %d: %.1f s, front_distance %.3f m", done_ + 1, elapsed(),
              last_range_);
            phase_ = Phase::PUSH;
            phase_start_ = now();
          }
          publish_twist(approach_speed_);
          break;
        }
      case Phase::KICK:
        // Parado kick_s; luego sigue la aproximación (sin reiniciar su tiempo máximo).
        if ((now() - kick_start_).seconds() >= kick_s_) {
          phase_ = Phase::APPROACH;
          progress_time_ = now();
        } else {
          publish_twist(0.0);
        }
        break;
      case Phase::PUSH:
        // La cabeza contra la contrahuella: los pasos que sobran la empujan y cuadran el robot (idea de Justo).
        if (elapsed() >= push_s_) {
          publish_twist(0.0);
          phase_ = Phase::SETTLE;
          phase_start_ = now();
        } else {
          publish_twist(approach_speed_);
        }
        break;
      case Phase::SETTLE:
        if (elapsed() >= settle_s_) {send_climb();}
        break;
      default:
        break;
    }
  }

  // Elige el lado y la distancia del rodeo con el ángulo del tubo (mediana de lo que vio en SENSE).
  void plan_side()
  {
    std::vector<double> v;
    for (double a : samples_) {if (std::isfinite(a)) {v.push_back(a);}}
    double angle = std::numeric_limits<double>::quiet_NaN();
    if (!v.empty()) {
      std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
      angle = v[v.size() / 2];
    }
    // y del tubo en base_link (> 0 = a la izquierda); sin ver nada se supone centrado.
    const double tube_y = std::isfinite(angle) ? tube_x_ * std::tan(angle) : 0.0;
    std::string side = side_;
    if (side == "auto") {
      if (std::isfinite(angle) && std::abs(angle) * 180.0 / M_PI > centre_deg_) {
        side = tube_y > 0.0 ? "right" : "left";
      } else {
        side = default_side_;
      }
    }
    side_sign_ = side == "left" ? 1.0 : -1.0;
    // Hay que acabar con |y_robot - tube_y| >= clearance, saliendo de y = 0.
    // A la izquierda: y_robot >= tube_y + clearance; a la derecha: y_robot <= tube_y - clearance.
    const double target = std::max(side_min_, clearance_ + side_sign_ * tube_y);
    side_dist_ = target;
    side_time_ = target / side_speed_;
    RCLCPP_INFO(get_logger(), "tube angle %.1f deg (%zu/%zu valid), tube y %.3f m -> go %s %.3f m (%.1f s)",
      angle * 180.0 / M_PI, v.size(), samples_.size(), tube_y, side.c_str(), target, side_time_);
    phase_ = Phase::SIDE;
    phase_start_ = now();
    set_state("SIDE " + side);
  }

  void send_climb()
  {
    phase_ = Phase::CLIMB;
    set_state("CLIMB " + std::to_string(done_ + 1) + "/" + std::to_string(steps_));
    ExecuteEmote::Goal goal;
    goal.emote_name = emote_;
    rclcpp_action::Client<ExecuteEmote>::SendGoalOptions opts;
    opts.goal_response_callback = [this](GoalHandle::SharedPtr g) {
        goal_ = g;
        if (!g) {phase_ = Phase::DONE; set_state("FAILED: emote rejected");}
      };
    opts.result_callback = [this](const GoalHandle::WrappedResult & r) {
        goal_.reset();
        if (phase_ != Phase::CLIMB) {return;}
        if (r.code != rclcpp_action::ResultCode::SUCCEEDED || !r.result->success) {
          phase_ = Phase::DONE;
          set_state("FAILED: emote " + emote_ + " did not succeed");
          return;
        }
        ++done_;
        if (done_ >= steps_) {phase_ = Phase::DONE; set_state("DONE"); return;}
        if (turn_s_ > 0.0) {
          phase_ = Phase::TURN;
          phase_start_ = now();
          set_state("TURN " + std::to_string(done_ + 1) + "/" + std::to_string(steps_));
        } else {
          begin_approach();
        }
      };
    client_->async_send_goal(goal, opts);
  }

  std::string side_, default_side_;
  double sense_s_, tube_x_, clearance_, side_min_, side_cmd_, side_speed_, centre_deg_;
  double side_sign_{-1.0}, side_time_{0.0}, side_dist_{0.0}, side_turn_s_per_m_;
  std::vector<double> samples_;
  rclcpp::Subscription<std_msgs::msg::Float64>::SharedPtr obstacle_sub_;
  std::string emote_;
  int steps_;
  double approach_speed_, stop_distance_, approach_max_s_, settle_s_, push_s_, turn_s_, turn_speed_;
  int close_count_;
  double stall_s_, kick_s_, best_range_{0.0};
  rclcpp::Time progress_time_, kick_start_;
  int done_{0}, close_{0};
  long range_msgs_{0};
  double last_range_{std::numeric_limits<double>::infinity()};
  Phase phase_{Phase::IDLE};
  rclcpp::Time phase_start_;
  GoalHandle::SharedPtr goal_;
  rclcpp_action::Client<ExecuteEmote>::SharedPtr client_;
  rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr cmd_pub_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr state_pub_;
  rclcpp::Subscription<sensor_msgs::msg::Range>::SharedPtr range_sub_;
  rclcpp::Service<std_srvs::srv::Trigger>::SharedPtr start_srv_, stop_srv_;
  rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<Climb>());
  rclcpp::shutdown();
  return 0;
}
