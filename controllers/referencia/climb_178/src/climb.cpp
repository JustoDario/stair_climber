// Referencia del torneo (categoría subida): manda el emote climb_178 una vez por peldaño. Es lo que había antes del
// torneo (aproximación + alineación contra la contrahuella + subida + piernas a la huella + marcha, ≈ 122 s/peldaño).
// Contrato (TORNEO.md): /stair_climber/start y /stair_climber/stop (std_srvs/Trigger), estado en
// /stair_climber/controller_state (std_msgs/String).
#include <memory>
#include <string>

#include "lsrc_interfaces/action/execute_emote.hpp"
#include "rclcpp/rclcpp.hpp"
#include "rclcpp_action/rclcpp_action.hpp"
#include "std_msgs/msg/string.hpp"
#include "std_srvs/srv/trigger.hpp"

using ExecuteEmote = lsrc_interfaces::action::ExecuteEmote;
using GoalHandle = rclcpp_action::ClientGoalHandle<ExecuteEmote>;

class Climb : public rclcpp::Node
{
public:
  Climb()
  : Node("referencia_climb_178_climb")
  {
    emote_ = declare_parameter<std::string>("climb_emote", "climb_178");
    steps_ = declare_parameter<int>("steps", 3);
    client_ = rclcpp_action::create_client<ExecuteEmote>(this, "/stair_climber/execute_emote");
    state_pub_ = create_publisher<std_msgs::msg::String>("/stair_climber/controller_state", 10);
    start_srv_ = create_service<std_srvs::srv::Trigger>("/stair_climber/start",
        [this](const std::shared_ptr<std_srvs::srv::Trigger::Request>,
        std::shared_ptr<std_srvs::srv::Trigger::Response> res) {
          if (running_) {res->success = false; res->message = "already running"; return;}
          if (!client_->action_server_is_ready()) {res->success = false; res->message = "no emote server"; return;}
          running_ = true;
          done_ = 0;
          res->success = true;
          res->message = "climbing " + std::to_string(steps_) + " steps";
          next_step();
        });
    stop_srv_ = create_service<std_srvs::srv::Trigger>("/stair_climber/stop",
        [this](const std::shared_ptr<std_srvs::srv::Trigger::Request>,
        std::shared_ptr<std_srvs::srv::Trigger::Response> res) {
          running_ = false;
          if (goal_) {client_->async_cancel_goal(goal_);}
          set_state("STOPPED");
          res->success = true;
        });
    set_state("IDLE");
  }

private:
  void set_state(const std::string & s)
  {
    std_msgs::msg::String msg;
    msg.data = s;
    state_pub_->publish(msg);
    RCLCPP_INFO(get_logger(), "%s", s.c_str());
  }

  void next_step()
  {
    if (!running_) {return;}
    if (done_ >= steps_) {running_ = false; set_state("DONE"); return;}
    set_state("CLIMB " + std::to_string(done_ + 1) + "/" + std::to_string(steps_));
    ExecuteEmote::Goal goal;
    goal.emote_name = emote_;
    rclcpp_action::Client<ExecuteEmote>::SendGoalOptions opts;
    opts.goal_response_callback = [this](GoalHandle::SharedPtr g) {
        goal_ = g;
        if (!g) {running_ = false; set_state("FAILED: emote rejected");}
      };
    opts.result_callback = [this](const GoalHandle::WrappedResult & r) {
        goal_.reset();
        if (!running_) {return;}
        if (r.code != rclcpp_action::ResultCode::SUCCEEDED || !r.result->success) {
          running_ = false;
          set_state("FAILED: emote " + emote_ + " did not succeed");
          return;
        }
        ++done_;
        next_step();
      };
    client_->async_send_goal(goal, opts);
  }

  std::string emote_;
  int steps_;
  int done_{0};
  bool running_{false};
  GoalHandle::SharedPtr goal_;
  rclcpp_action::Client<ExecuteEmote>::SharedPtr client_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr state_pub_;
  rclcpp::Service<std_srvs::srv::Trigger>::SharedPtr start_srv_, stop_srv_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<Climb>());
  rclcpp::shutdown();
  return 0;
}
