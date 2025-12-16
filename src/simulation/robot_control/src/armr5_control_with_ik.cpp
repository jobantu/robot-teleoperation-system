#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/joint_state.hpp>
#include <trajectory_msgs/msg/joint_trajectory.hpp>
#include <trajectory_msgs/msg/joint_trajectory_point.hpp>

#include <QApplication>
#include <QMainWindow>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QDoubleValidator>
#include <QMetaType>
#include <QObject>
#include <QTimer>

// Qt Charts
#include <QtCharts/QChartView>
#include <QtCharts/QChart>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>
#include <QtCharts/QLegend>

#include <vector>
#include <thread>
#include <stdexcept>
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <deque>
#include <mutex>

QT_CHARTS_USE_NAMESPACE

static inline double deg2rad(double d) { return d * M_PI / 180.0; }
static inline double rad2deg(double r) { return r * 180.0 / M_PI; }
static inline double clamp(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }

class ArmR5ControlGUI : public QObject, public rclcpp::Node {
  Q_OBJECT
public:
  ArmR5ControlGUI(const rclcpp::NodeOptions &options)
    : QObject(nullptr), rclcpp::Node("armr5_control_gui", options)
  {
    qRegisterMetaType<std::vector<double>>("std::vector<double>");

    // Connect the signal to the slot for updating labels
    connect(this, &ArmR5ControlGUI::jointStateUpdated, this, &ArmR5ControlGUI::updateJointLabels);

    // --- Parameters (defaults adapted to YOUR SDF) ---
    joint_names_ = this->declare_parameter<std::vector<std::string>>(
      "joint_names", {"R0_Yaw","R1_Pitch","R2_Pitch","R3_Yaw","R4_Pitch"});

    trajectory_topic_ = this->declare_parameter<std::string>(
      "trajectory_topic", "/armr5_controller/joint_trajectory");

    max_vel_ = this->declare_parameter<std::vector<double>>(
      "max_velocity", std::vector<double>(joint_names_.size(), 1.0));
    max_acc_ = this->declare_parameter<std::vector<double>>(
      "max_acceleration", std::vector<double>(joint_names_.size(), 1.5));

    sample_rate_hz_ = this->declare_parameter<double>("sample_rate_hz", 100.0);
    safety_factor_   = this->declare_parameter<double>("safety_factor", 1.25);
    min_duration_    = this->declare_parameter<double>("min_duration", 1.0);
    max_duration_    = this->declare_parameter<double>("max_duration", 10.0);
    start_delay_sec_ = this->declare_parameter<double>("start_delay_sec", 0.3);

    // --- SDF-derived IK geometry (meters) ---
    L1_ = this->declare_parameter<double>("L1_shoulder_to_elbow", 0.22112379);
    L2_ = this->declare_parameter<double>("L2_elbow_to_wrist",   0.2325);
    L_tool_ = this->declare_parameter<double>("L_tool_offset",   0.00); // tool length beyond wrist (if any)

    if (max_vel_.size() != joint_names_.size()) max_vel_.assign(joint_names_.size(), 1.0);
    if (max_acc_.size() != joint_names_.size()) max_acc_.assign(joint_names_.size(), 1.5);

    current_pos_rad_.assign(joint_names_.size(), 0.0);
    have_state_ = false;

    // --- Recording/plot config ---
    horizon_sec_ = this->declare_parameter<double>("plot_horizon_sec", 15.0); // rolling window
    auto_rescale_y_ = this->declare_parameter<bool>("plot_auto_rescale_y", true);
    plotting_enabled_ = true;
    command_epoch_ = this->get_clock()->now(); // now; reset on each command

    // Initialize last target
    last_target_deg_.assign(joint_names_.size(), 0.0);

    // --- ROS I/O ---
    joint_sub_ = create_subscription<sensor_msgs::msg::JointState>(
      "/joint_states", rclcpp::SensorDataQoS(),
      std::bind(&ArmR5ControlGUI::jointStateCallback, this, std::placeholders::_1));

    traj_pub_ = create_publisher<trajectory_msgs::msg::JointTrajectory>(
      trajectory_topic_, rclcpp::QoS(10));
  }

  void init(rclcpp::Node::SharedPtr self, int &argc, char **argv) {
    self_ = self;
    app_ = new QApplication(argc, argv);
    setupGUI();
    startPlotTimer();
  }

  void run() {
    rclcpp::executors::MultiThreadedExecutor exec;
    exec.add_node(self_);
    std::thread ros_thread([&]() { exec.spin(); });
    app_->exec();
    exec.cancel();
    ros_thread.join();
    self_.reset();
    delete app_;
  }

Q_SIGNALS:
  void jointStateUpdated(const std::vector<double> &angles_deg);

private:
  // --- ROS ---
  rclcpp::Node::SharedPtr self_;
  rclcpp::Subscription<sensor_msgs::msg::JointState>::SharedPtr joint_sub_;
  rclcpp::Publisher<trajectory_msgs::msg::JointTrajectory>::SharedPtr traj_pub_;

  // --- Params/state ---
  std::vector<std::string> joint_names_;
  std::vector<double> max_vel_, max_acc_;
  std::string trajectory_topic_;
  double sample_rate_hz_, safety_factor_, min_duration_, max_duration_, start_delay_sec_;
  double L1_, L2_, L_tool_;

  std::vector<double> current_pos_rad_;
  std::mutex state_mutex_;
  bool have_state_;

  // --- GUI widgets ---
  QApplication *app_ = nullptr;
  QMainWindow *window_ = nullptr;
  std::vector<QLineEdit*> angle_entries_;
  std::vector<QLabel*> angle_labels_;
  std::vector<QLabel*> max_vel_labels_;
  std::vector<QLabel*> max_acc_labels_;
  std::vector<QLabel*> diff_labels_; // New: for displaying diff (input target - reached)
  QLabel *status_label_ = nullptr;
  QLineEdit *x_entry_ = nullptr, *y_entry_ = nullptr, *z_entry_ = nullptr;

  // Charts
  QChartView *xyz_chart_view_ = nullptr;
  QChartView *ang_chart_view_ = nullptr;
  QChart *xyz_chart_ = nullptr;
  QChart *ang_chart_ = nullptr;
  QLineSeries *x_series_ = nullptr;
  QLineSeries *y_series_ = nullptr;
  QLineSeries *z_series_ = nullptr;
  std::vector<QLineSeries*> joint_series_; // 5 series for joints
  QValueAxis *t_axis_xyz_ = nullptr, *y_axis_xyz_ = nullptr;
  QValueAxis *t_axis_ang_ = nullptr, *y_axis_ang_ = nullptr;

  // Plotting buffers
  double horizon_sec_;
  bool auto_rescale_y_;
  bool plotting_enabled_;
  rclcpp::Time command_epoch_;
  QTimer *plot_timer_ = nullptr;

  // Last target for comparison
  std::vector<double> last_target_deg_;

  // --- ROS callbacks ---
  void jointStateCallback(const sensor_msgs::msg::JointState::SharedPtr msg) {
    std::unordered_map<std::string, double> m;
    m.reserve(msg->name.size());
    for (size_t i = 0; i < msg->name.size(); ++i) {
      double p = (i < msg->position.size()) ? msg->position[i] : 0.0;
      m[msg->name[i]] = p;
    }
    bool ok = true;
    std::vector<double> degs(joint_names_.size(), 0.0);
    {
      std::lock_guard<std::mutex> lock(state_mutex_);
      for (size_t i = 0; i < joint_names_.size(); ++i) {
        auto it = m.find(joint_names_[i]);
        if (it == m.end()) { ok = false; break; }
        current_pos_rad_[i] = it->second;
        degs[i] = rad2deg(it->second);
      }
      if (ok) {
        have_state_ = true;
      }
    }
    if (ok) {
      Q_EMIT jointStateUpdated(degs);
    }
  }

  // Helper: rescale Y axis to include series (optionally union with previous limit)
  void rescaleYAxis(QLineSeries *series, QValueAxis *axis, bool union_with_current = false) {
    if (!series->count()) return;
    qreal miny = series->pointsVector().first().y();
    qreal maxy = miny;
    for (const QPointF &p : series->pointsVector()) {
      if (p.y() < miny) miny = p.y();
      if (p.y() > maxy) maxy = p.y();
    }
    qreal pad = 0.05 * std::max(1.0, std::abs(maxy - miny));
    if (!union_with_current) {
      axis->setRange(miny - pad, maxy + pad);
    } else {
      qreal cur_min = axis->min();
      qreal cur_max = axis->max();
      axis->setRange(std::min(cur_min, miny - pad), std::max(cur_max, maxy + pad));
    }
  }

  void updatePlots() {
    if (!plotting_enabled_) return;

    const rclcpp::Time now = this->get_clock()->now();
    const double t = (now - command_epoch_).seconds();

    std::vector<double> pos_rad;
    {
      std::lock_guard<std::mutex> lock(state_mutex_);
      if (!have_state_) return;
      pos_rad = current_pos_rad_;
    }

    std::vector<double> angles_deg(joint_names_.size());
    for (size_t i = 0; i < joint_names_.size(); ++i) {
      angles_deg[i] = rad2deg(pos_rad[i]);
    }

    // Compute XYZ from angles
    double q0 = 0, q1 = 0, q2 = 0;
    for (size_t i = 0; i < joint_names_.size(); ++i) {
      if (joint_names_[i] == "R0_Yaw") q0 = pos_rad[i];
      if (joint_names_[i] == "R1_Pitch") q1 = pos_rad[i];
      if (joint_names_[i] == "R2_Pitch") q2 = pos_rad[i];
    }
    const double s = L1_ * std::cos(q1) + L2_ * std::cos(q1 + q2) + L_tool_;
    const double z_val = L1_ * std::sin(q1) + L2_ * std::sin(q1 + q2);
    double X = s * std::cos(q0);
    double Y = s * std::sin(q0);
    double Z = z_val;
    const double Xc = X * 100.0, Yc = Y * 100.0, Zc = Z * 100.0;

    // Maintain rolling window: remove old points
    const double xmin = std::max(0.0, t - horizon_sec_);
    const double xmax = std::max(horizon_sec_, t);

    auto remove_old = [xmin](QLineSeries *series) {
      while (series->count() > 0 && series->at(0).x() < xmin) {
        series->remove(0);
      }
    };
    remove_old(x_series_);
    remove_old(y_series_);
    remove_old(z_series_);
    for (auto *s : joint_series_) {
      remove_old(s);
    }

    // Append new points
    x_series_->append(t, Xc);
    y_series_->append(t, Yc);
    z_series_->append(t, Zc);
    for (size_t i = 0; i < joint_names_.size(); ++i) {
      joint_series_[i]->append(t, angles_deg[i]);
    }

    // Update axes
    t_axis_xyz_->setRange(xmin, xmax);
    t_axis_ang_->setRange(xmin, xmax);

    // Auto-scale Y if enabled
    if (auto_rescale_y_) {
      rescaleYAxis(x_series_, y_axis_xyz_);
      rescaleYAxis(y_series_, y_axis_xyz_, true);
      rescaleYAxis(z_series_, y_axis_xyz_, true);
      rescaleYAxis(joint_series_[0], y_axis_ang_);
      for (size_t i = 1; i < joint_series_.size(); ++i) {
        rescaleYAxis(joint_series_[i], y_axis_ang_, true);
      }
    }
  }

  void startPlotTimer() {
    plot_timer_ = new QTimer(this);
    connect(plot_timer_, &QTimer::timeout, this, &ArmR5ControlGUI::updatePlots);
    plot_timer_->start(100); // Update every 100 ms
  }

  void updateJointLabels(const std::vector<double> &angles_deg) {
    for (size_t i = 0; i < angles_deg.size() && i < angle_labels_.size(); ++i) {
      angle_labels_[i]->setText(
        QString("%1: %2°").arg(joint_names_[i].c_str()).arg(angles_deg[i], 0, 'f', 5)
      );
      // Update diff: input (last target) - reached (current)
      double diff = last_target_deg_[i] - angles_deg[i];
      diff_labels_[i]->setText(
        QString("Diff: %1°").arg(diff, 0, 'f', 5)
      );
    }
  }

  void setupGUI() {
    window_ = new QMainWindow();
    QWidget *central = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(central);

    // --- Joint angle rows ---
    angle_entries_.resize(joint_names_.size());
    angle_labels_.resize(joint_names_.size());
    max_vel_labels_.resize(joint_names_.size());
    max_acc_labels_.resize(joint_names_.size());
    diff_labels_.resize(joint_names_.size());
    for (size_t i = 0; i < joint_names_.size(); ++i) {
      QHBoxLayout *row = new QHBoxLayout();
      angle_labels_[i] = new QLabel(QString("%1: --").arg(joint_names_[i].c_str()));
      angle_entries_[i] = new QLineEdit("0");
      angle_entries_[i]->setMaximumWidth(80); // Make input box smaller
      diff_labels_[i] = new QLabel("Diff: 0.00000°");
      max_vel_labels_[i] = new QLabel(QString("Max Vel: %1 rad/s").arg(max_vel_[i], 0, 'f', 2));
      max_acc_labels_[i] = new QLabel(QString("Max Acc: %1 rad/s²").arg(max_acc_[i], 0, 'f', 2));
      auto *angVal = new QDoubleValidator(-180.0, 180.0, 5);
      angVal->setNotation(QDoubleValidator::StandardNotation);
      angle_entries_[i]->setValidator(angVal);
      row->addWidget(angle_labels_[i]);
      row->addWidget(angle_entries_[i]);
      row->addWidget(diff_labels_[i]);
      row->addWidget(max_vel_labels_[i]);
      row->addWidget(max_acc_labels_[i]);
      layout->addLayout(row);
    }

    QPushButton *joint_button = new QPushButton("Move to Joint Angles");

    joint_button->setStyleSheet(
        "QPushButton {"
        "   background-color: #84a7cfff; /* A nicer shade of green */"
        "   color: white;"
        "   border: none; /* Optional: removes the default border */"
        "   padding: 5px; /* Optional: adds some space inside the button */"
        "}"
        "QPushButton:hover {"
        "   background-color: #4871b4ff; /* A slightly darker green on hover */"
        "}"
        "QPushButton:pressed {"
        "   background-color: #393f91ff; /* An even darker green when pressed */"
        "}"
    );

    QObject::connect(joint_button, &QPushButton::clicked, [this]() { moveToJointAngles(); });
    layout->addWidget(joint_button);

    // --- XYZ inputs ---
    layout->addWidget(new QLabel("Enter X, Y, Z (cm):"));
    QHBoxLayout *xyz_row = new QHBoxLayout();
    x_entry_ = new QLineEdit("0");
    y_entry_ = new QLineEdit("0");
    z_entry_ = new QLineEdit("0");
    auto *xVal = new QDoubleValidator(-1000.0, 1000.0, 5);
    auto *yVal = new QDoubleValidator(-1000.0, 1000.0, 5);
    auto *zVal = new QDoubleValidator(-1000.0, 1000.0, 5);
    xVal->setNotation(QDoubleValidator::StandardNotation);
    yVal->setNotation(QDoubleValidator::StandardNotation);
    zVal->setNotation(QDoubleValidator::StandardNotation);
    x_entry_->setValidator(xVal);
    y_entry_->setValidator(yVal);
    z_entry_->setValidator(zVal);
    xyz_row->addWidget(new QLabel("X:")); xyz_row->addWidget(x_entry_);
    xyz_row->addWidget(new QLabel("Y:")); xyz_row->addWidget(y_entry_);
    xyz_row->addWidget(new QLabel("Z:")); xyz_row->addWidget(z_entry_);
    layout->addLayout(xyz_row);

    QPushButton *cartesian_button = new QPushButton("Move to Position");
    QObject::connect(cartesian_button, &QPushButton::clicked, [this]() { moveToCartesianPosition(); });
    layout->addWidget(cartesian_button);

    // --- Charts ---
    setupCharts(layout);

    status_label_ = new QLabel("Ready (5-DOF, SDF IK + quintic trajectories + live plots)");
    layout->addWidget(status_label_);

    window_->setCentralWidget(central);
    window_->resize(900, 700);
    window_->show();
  }

  void setupCharts(QVBoxLayout *layout) {
    // XYZ chart
    xyz_chart_ = new QChart();
    xyz_chart_->setTitle("End-effector XYZ (shoulder frame, cm)");
    x_series_ = new QLineSeries(); x_series_->setName("X (cm)");
    y_series_ = new QLineSeries(); y_series_->setName("Y (cm)");
    z_series_ = new QLineSeries(); z_series_->setName("Z (cm)");
    xyz_chart_->addSeries(x_series_);
    xyz_chart_->addSeries(y_series_);
    xyz_chart_->addSeries(z_series_);
    t_axis_xyz_ = new QValueAxis(); t_axis_xyz_->setTitleText("Time (s)"); t_axis_xyz_->setRange(0, horizon_sec_);
    y_axis_xyz_ = new QValueAxis(); y_axis_xyz_->setTitleText("Position (cm)"); y_axis_xyz_->setRange(-50, 50);
    xyz_chart_->addAxis(t_axis_xyz_, Qt::AlignBottom);
    xyz_chart_->addAxis(y_axis_xyz_, Qt::AlignLeft);
    x_series_->attachAxis(t_axis_xyz_); x_series_->attachAxis(y_axis_xyz_);
    y_series_->attachAxis(t_axis_xyz_); y_series_->attachAxis(y_axis_xyz_);
    z_series_->attachAxis(t_axis_xyz_); z_series_->attachAxis(y_axis_xyz_);
    xyz_chart_->legend()->setVisible(true);
    xyz_chart_view_ = new QChartView(xyz_chart_);
    xyz_chart_view_->setMinimumHeight(250);
    layout->addWidget(xyz_chart_view_);

    // Angles chart
    ang_chart_ = new QChart();
    ang_chart_->setTitle("Joint Angles (deg)");
    joint_series_.resize(joint_names_.size());
    for (size_t i = 0; i < joint_names_.size(); ++i) {
      joint_series_[i] = new QLineSeries();
      joint_series_[i]->setName(QString::fromStdString(joint_names_[i]));
      ang_chart_->addSeries(joint_series_[i]);
    }
    t_axis_ang_ = new QValueAxis(); t_axis_ang_->setTitleText("Time (s)"); t_axis_ang_->setRange(0, horizon_sec_);
    y_axis_ang_ = new QValueAxis(); y_axis_ang_->setTitleText("Angle (deg)"); y_axis_ang_->setRange(-180, 180);
    ang_chart_->addAxis(t_axis_ang_, Qt::AlignBottom);
    ang_chart_->addAxis(y_axis_ang_, Qt::AlignLeft);
    for (auto *s : joint_series_) { s->attachAxis(t_axis_ang_); s->attachAxis(y_axis_ang_); }
    ang_chart_->legend()->setVisible(true);
    ang_chart_view_ = new QChartView(ang_chart_);
    ang_chart_view_->setMinimumHeight(250);
    layout->addWidget(ang_chart_view_);
  }

  // --- Quintic trajectory (same as before) ---
  struct Coeffs { double a0, a1, a2, a3, a4, a5; };
  static Coeffs quintic_zero_bv_ba(double q0, double q1, double T) {
    const double dq = q1 - q0;
    Coeffs c;
    c.a0 = q0; c.a1 = 0.0; c.a2 = 0.0;
    c.a3 = 10.0 * dq / (T * T * T);
    c.a4 = -15.0 * dq / (T * T * T * T);
    c.a5 = 6.0 * dq / (T * T * T * T * T);
    return c;
  }
  static void eval_quintic(const Coeffs &c, double t, double &q, double &qd, double &qdd) {
    const double t2 = t * t, t3 = t2 * t, t4 = t3 * t, t5 = t4 * t;
    q = c.a0 + c.a1 * t + c.a2 * t2 + c.a3 * t3 + c.a4 * t4 + c.a5 * t5;
    qd = c.a1 + 2 * c.a2 * t + 3 * c.a3 * t2 + 4 * c.a4 * t3 + 5 * c.a5 * t4;
    qdd = 2 * c.a2 + 6 * c.a3 * t + 12 * c.a4 * t2 + 20 * c.a5 * t3;
  }
  double compute_duration_sync(const std::vector<double> &q0,
                               const std::vector<double> &q1) const {
    double T = min_duration_;
    for (size_t i = 0; i < q0.size(); ++i) {
      double dq = std::fabs(q1[i] - q0[i]) + 1e-9;
      double t_vel = dq / std::max(1e-6, max_vel_[i]);
      double t_acc = 2.0 * std::sqrt(dq / std::max(1e-6, max_acc_[i]));
      double ti = std::max(t_vel, t_acc);
      T = std::max(T, ti);
    }
    T *= safety_factor_;
    T = std::clamp(T, min_duration_, max_duration_);
    return T;
  }

  // Clears plots and resets time zero to "now"
  void resetPlotsForNewCommand(double expect_duration_sec) {
    (void)expect_duration_sec;
    command_epoch_ = this->get_clock()->now();
    x_series_->clear(); y_series_->clear(); z_series_->clear();
    for (auto *s : joint_series_) s->clear();
    t_axis_xyz_->setRange(0, std::max(horizon_sec_, expect_duration_sec));
    t_axis_ang_->setRange(0, std::max(horizon_sec_, expect_duration_sec));
    if (!auto_rescale_y_) {
      y_axis_xyz_->setRange(-50, 50);
      y_axis_ang_->setRange(-180, 180);
    }
  }

  void plan_and_publish(const std::vector<double> &q_target_rad) {
    std::vector<double> q0;
    {
      std::lock_guard<std::mutex> lock(state_mutex_);
      if (!have_state_) { status_label_->setText("Error: No joint_states yet."); return; }
      q0 = current_pos_rad_;
    }
    if (q_target_rad.size() != joint_names_.size()) {
      status_label_->setText("Error: Target size != joint count."); return;
    }

    const std::vector<double> q1 = q_target_rad;
    const double T = compute_duration_sync(q0, q1);
    const double dt = 1.0 / std::max(10.0, sample_rate_hz_);
    const int N = std::max(2, static_cast<int>(std::ceil(T / dt)));

    std::vector<Coeffs> coeffs(joint_names_.size());
    for (size_t i = 0; i < joint_names_.size(); ++i)
      coeffs[i] = quintic_zero_bv_ba(q0[i], q1[i], T);

    trajectory_msgs::msg::JointTrajectory traj;
    traj.joint_names = joint_names_;

    for (int k = 1; k <= N; ++k) {
      double t = std::min(T, k * dt);
      trajectory_msgs::msg::JointTrajectoryPoint pt;
      pt.positions.resize(joint_names_.size());
      pt.velocities.resize(joint_names_.size());
      pt.accelerations.resize(joint_names_.size());
      for (size_t i = 0; i < joint_names_.size(); ++i) {
        double q, qd, qdd;
        eval_quintic(coeffs[i], t, q, qd, qdd);
        pt.positions[i] = q;
        pt.velocities[i] = qd;
        pt.accelerations[i] = qdd;
      }
      pt.time_from_start = rclcpp::Duration::from_seconds(t);
      traj.points.push_back(pt);
    }

    // Reset plots from "t=0" for this command and publish
    resetPlotsForNewCommand(T);

    traj.header.stamp = this->get_clock()->now() + rclcpp::Duration::from_seconds(start_delay_sec_);
    traj_pub_->publish(traj);

    RCLCPP_INFO(get_logger(), "Published trajectory: T=%.3f s, %zu points -> %s",
                T, traj.points.size(), trajectory_topic_.c_str());
    status_label_->setText(QString("Published trajectory (T=%1 s, %2 pts)")
                           .arg(T, 0, 'f', 2).arg(traj.points.size()));
  }

  // --- GUI: joint angles (unchanged logic; 5-decimal inputs) ---
  void moveToJointAngles() {
    std::vector<double> target_deg(joint_names_.size(), 0.0);
    for (size_t i = 0; i < joint_names_.size(); ++i) {
      bool ok = false;
      double v = angle_entries_[i]->text().toDouble(&ok);
      if (!ok || v < -180.0 || v > 180.0) {
        status_label_->setText(QString("Error: Angle %1 out of [-180,180]").arg(i));
        return;
      }
      target_deg[i] = v;
    }
    last_target_deg_ = target_deg; // Update last target for diff
    std::vector<double> q_target_rad(target_deg.size());
    std::transform(target_deg.begin(), target_deg.end(), q_target_rad.begin(), deg2rad);
    plan_and_publish(q_target_rad);
  }


  void moveToCartesianPosition() {
    // Read GUI XYZ (cm) and convert to meters
    bool okx=false, oky=false, okz=false;
    double x_cm = x_entry_->text().toDouble(&okx);
    double y_cm = y_entry_->text().toDouble(&oky);
    double z_cm = z_entry_->text().toDouble(&okz);
    if (!okx || !oky || !okz) { status_label_->setText("Invalid X/Y/Z"); return; }
    const double Xg = x_cm / 100.0;   // GUI X (horizontal)
    const double Yg = y_cm / 100.0;   // GUI Y (horizontal)
    const double Zg = z_cm / 100.0;   // GUI Z (vertical)

    // -------------------- FRAME FIXUPS (constants) --------------------
    // Axis mapping from GUI -> robot base frame
    enum { MAP_KEEP=0, MAP_SWAP_YZ=1, MAP_SWAP_XZ=2 };
    constexpr int MAP = MAP_SWAP_XZ;        // <— swap X <-> Z so X/Y are horizontal and Z is vertical

    // The shoulder/elbow pitch about X in your URDF, so the planar 2-link bends in Y–Z.
    constexpr bool PLANE_IS_YZ = true;

    // Optional extra yaw rotation of the horizontal plane (deg). Use ±90 if X/Y look rotated.
    constexpr double YAW_FIX_DEG = 0.0;

    // -----------------------------------------------------------------
    // Apply axis mapping (GUI -> base)
    double xb = Xg, yb = Yg, zb = Zg;
    if (MAP == MAP_SWAP_YZ)      { std::swap(yb, zb); }
    else if (MAP == MAP_SWAP_XZ) { std::swap(xb, zb); }

    // -------- Stable yaw selection (avoid sudden spins) --------
    double q0_now = 0.0;
    int idx_R0 = -1;
    for (size_t i = 0; i < joint_names_.size(); ++i)
      if (joint_names_[i] == "R0_Yaw") { idx_R0 = (int)i; break; }
    {
      std::lock_guard<std::mutex> lock(state_mutex_);
      if (!have_state_) { status_label_->setText("Error: No joint_states yet."); return; }
      if (idx_R0 >= 0) q0_now = current_pos_rad_[idx_R0];
    }
    auto wrapToPi = [](double a){ double b = std::fmod(a+M_PI, 2*M_PI); if (b<0) b+=2*M_PI; return b-M_PI; };
    auto nearest   = [&](double des, double ref){ return ref + wrapToPi(des - ref); };

    // Place target in the bending plane:
    // If plane is YZ (pitch about X), set yaw so x' = cos(q0)*xb + sin(q0)*yb = 0  => q0 = atan2(-xb, yb)
    double q0_des = PLANE_IS_YZ ? std::atan2(-xb, yb) : std::atan2(yb, xb);
    q0_des += deg2rad(YAW_FIX_DEG);
    const double horiz = std::hypot(xb, yb);
    double q0 = (horiz < 1e-6) ? q0_now : nearest(q0_des, q0_now);

    // -------- 2-link IK in the bending plane (L1_, L2_) --------
    const double s_in = std::sqrt(xb*xb + yb*yb);  // horizontal distance from shoulder
    const double z_in = zb;                        // vertical (up)

    const double r_full = std::hypot(s_in, z_in);
    if (r_full < 1e-6) { status_label_->setText("Target too close to shoulder."); return; }

    // Tool offset along shoulder->target ray (if L_tool_ > 0)
    const double dir_s = s_in / r_full, dir_z = z_in / r_full;
    const double s_w = s_in - L_tool_ * dir_s;
    const double z_w = z_in - L_tool_ * dir_z;

    // Reach check
    const double r = std::hypot(s_w, z_w);
    const double reach_min = std::fabs(L1_ - L2_);
    const double reach_max = (L1_ + L2_);
    if (r > reach_max + 1e-6 || r < reach_min - 1e-6) {
      status_label_->setText("Unreachable: outside planar reach.");
      RCLCPP_WARN(get_logger(), "IK unreachable: r=%.3f, reach=[%.3f, %.3f]", r, reach_min, reach_max);
      return;
    }

    // Elbow-down solution
    double c_elbow = clamp((r*r - L1_*L1_ - L2_*L2_) / (2.0 * L1_ * L2_), -1.0, 1.0);
    double q2 = std::acos(c_elbow);
    double alpha = std::atan2(z_w, s_w);
    double beta  = std::atan2(L2_ * std::sin(q2), L1_ + L2_ * std::cos(q2));
    double q1 = alpha - beta;

    // Neutral wrist joints (adjust later if needed)
    double q3 = 0.0, q4 = 0.0;

    // Assemble & clamp
    std::vector<double> q_target_rad(joint_names_.size(), 0.0);
    auto idx = [&](const char* name)->int{
      for (size_t i=0;i<joint_names_.size();++i) if (joint_names_[i]==name) return (int)i; return -1; };
    int i0=idx("R0_Yaw"), i1=idx("R1_Pitch"), i2=idx("R2_Pitch"), i3=idx("R3_Yaw"), i4=idx("R4_Pitch");
    if (i0>=0) q_target_rad[i0]=q0;
    if (i1>=0) q_target_rad[i1]=q1;
    if (i2>=0) q_target_rad[i2]=q2;
    if (i3>=0) q_target_rad[i3]=q3;
    if (i4>=0) q_target_rad[i4]=q4;
    for (double &q : q_target_rad) q = clamp(q, -1.57, 1.57);

    // Track diffs for the GUI
    std::vector<double> target_deg(q_target_rad.size());
    std::transform(q_target_rad.begin(), q_target_rad.end(), target_deg.begin(), rad2deg);
    last_target_deg_ = target_deg;

    RCLCPP_INFO(get_logger(),
                "GUI XYZ(%.2f,%.2f,%.2f cm) -> mapped base (%.3f,%.3f,%.3f m) | q=[%.3f %.3f %.3f %.3f %.3f]",
                x_cm, y_cm, z_cm, xb, yb, zb, q0, q1, q2, q3, q4);

    plan_and_publish(q_target_rad);
  }



};

#include "armr5_control_with_ik.moc"  // keep if your build expects it; harmless otherwise

int main(int argc, char **argv) {
  rclcpp::init(argc, argv);
  try {
    auto node = std::make_shared<ArmR5ControlGUI>(rclcpp::NodeOptions());
    node->init(node, argc, argv);
    node->run();
  } catch (const std::exception &e) {
    std::cerr << "Main exception: " << e.what() << std::endl;
    rclcpp::shutdown();
    return 1;
  }
  rclcpp::shutdown();
  return 0;
}