// erik/subida_rapida (categoría subida, TORNEO.md): por cada peldaño, gatea hasta la contrahuella con /cmd_vel
// mirando /front_distance (HC-SR04) y manda un emote de subida re-temporizado de climb_178 (config/emotes.yaml,
// generado por tools/generar_emotes.py). La referencia anda siempre 16 ciclos fijos (32 s) antes de subir; aquí la
// aproximación acaba en cuanto el sensor ve la contrahuella cerca, y el emote solo hace unos ciclos de alineación.
//
// Contrato: /stair_climber/start y /stair_climber/stop (std_srvs/Trigger), estado en
// /stair_climber/controller_state (std_msgs/String).
#include <chrono>
#include <cmath>
#include <memory>
#include <string>

#include "geometry_msgs/msg/twist.hpp"
#include "lsrc_interfaces/action/execute_emote.hpp"
#include "rclcpp/rclcpp.hpp"
#include "rclcpp_action/rclcpp_action.hpp"
#include "sensor_msgs/msg/range.hpp"
#include "std_msgs/msg/string.hpp"
#include "std_srvs/srv/trigger.hpp"

using ExecuteEmote = lsrc_interfaces::action::ExecuteEmote;
using GoalHandle = rclcpp_action::ClientGoalHandle<ExecuteEmote>;
using namespace std::chrono_literals;

class Climb : public rclcpp::Node
{
public:
  Climb()
  : Node("erik_subida_rapida_climb")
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
          res->message = "climbing " + std::to_string(steps_) + " steps";
          begin_approach();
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
  enum class Phase {IDLE, KICK, TURN, APPROACH, PUSH, SETTLE, CLIMB, DONE};

  void set_state(const std::string & s)
  {
    std_msgs::msg::String msg;
    msg.data = s;
    state_pub_->publish(msg);
    RCLCPP_INFO(get_logger(), "%s", s.c_str());
  }

  void publish_twist(double vx, double wz = 0.0)
  {
    geometry_msgs::msg::Twist t;
    t.linear.x = vx;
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
