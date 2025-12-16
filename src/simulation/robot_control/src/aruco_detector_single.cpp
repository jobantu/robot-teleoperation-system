#include <ament_index_cpp/get_package_share_directory.hpp>
#include <cv_bridge/cv_bridge.hpp>
#include <geometry_msgs/msg/transform_stamped.hpp>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>
#include <sensor_msgs/msg/camera_info.hpp>
#include <tf2_ros/transform_broadcaster.h>

#include <opencv2/aruco.hpp>
#include <opencv2/calib3d.hpp>
#include <opencv2/opencv.hpp>

#include <Eigen/Dense>
#include <vector>
#include <memory>
#include <sstream>
#include <cmath>
#include <string>
#include <algorithm>

class ArucoDetectorSingle : public rclcpp::Node {
public:
  ArucoDetectorSingle()
  : Node("aruco_detector_single"),
    tf_broadcaster_(std::make_shared<tf2_ros::TransformBroadcaster>(this)),
    last_process_time_(this->now()),
    have_info1_(false),
    have_info2_(false)
  {
    // ---- Parameters ----
    this->declare_parameter<std::string>("image_topic1", "/camera1/image_raw");
    this->declare_parameter<std::string>("image_topic2", "/camera2/image_raw");
    this->declare_parameter<double>("marker_length", 0.1);
    this->declare_parameter<int>("width", 1280);
    this->declare_parameter<int>("height", 720);
    this->declare_parameter<double>("process_rate", 60.0);
    this->declare_parameter<bool>("enable_display", true);

    image_topic1_ = this->get_parameter("image_topic1").as_string();
    image_topic2_ = this->get_parameter("image_topic2").as_string();
    marker_length_ = this->get_parameter("marker_length").as_double();
    width_ = this->get_parameter("width").as_int();
    height_ = this->get_parameter("height").as_int();
    process_rate_ = this->get_parameter("process_rate").as_double();
    enable_display_ = this->get_parameter("enable_display").as_bool();

    // ---- Initialize intrinsics (placeholder; replaced once CameraInfo arrives) ----
    initializeCameraParameters(camMatrix1_, distCoeffs1_);
    initializeCameraParameters(camMatrix2_, distCoeffs2_);

    // ---- ArUco detector parameters (use Ptr for legacy API; deref for new API) ----
    parameters_ = cv::aruco::DetectorParameters::create();
    parameters_->adaptiveThreshWinSizeMin = 3;
    parameters_->adaptiveThreshWinSizeMax = 43;
    parameters_->adaptiveThreshWinSizeStep = 10;
    parameters_->adaptiveThreshConstant = 7;
    parameters_->cornerRefinementMethod = cv::aruco::CORNER_REFINE_SUBPIX;
    parameters_->cornerRefinementWinSize = 5;
    parameters_->minMarkerPerimeterRate = 0.02;
    parameters_->maxMarkerPerimeterRate = 4.0;
    parameters_->polygonalApproxAccuracyRate = 0.03;
    parameters_->minCornerDistanceRate = 0.05;

    // ---- Dictionaries to try (mirrors your Python list) ----
    dict_enums_ = {
      cv::aruco::DICT_4X4_50,
      cv::aruco::DICT_4X4_100,
      cv::aruco::DICT_4X4_250,
      cv::aruco::DICT_4X4_1000,
      cv::aruco::DICT_5X5_1000
    };

    // ---- QoS: use SensorDataQoS for Gazebo bridges ----
    auto sensor_qos = rclcpp::SensorDataQoS();

    // ---- Subscriptions ----
    camera_info_sub1_ = this->create_subscription<sensor_msgs::msg::CameraInfo>(
      cameraInfoTopic(image_topic1_), sensor_qos,
      std::bind(&ArucoDetectorSingle::cameraInfoCallback1, this, std::placeholders::_1));
    image_sub1_ = this->create_subscription<sensor_msgs::msg::Image>(
      image_topic1_, sensor_qos,
      std::bind(&ArucoDetectorSingle::imageCallback1, this, std::placeholders::_1));

    camera_info_sub2_ = this->create_subscription<sensor_msgs::msg::CameraInfo>(
      cameraInfoTopic(image_topic2_), sensor_qos,
      std::bind(&ArucoDetectorSingle::cameraInfoCallback2, this, std::placeholders::_1));
    image_sub2_ = this->create_subscription<sensor_msgs::msg::Image>(
      image_topic2_, sensor_qos,
      std::bind(&ArucoDetectorSingle::imageCallback2, this, std::placeholders::_1));

    // ---- Publishers ----
    img_pub1_ = this->create_publisher<sensor_msgs::msg::Image>("~/cam1/detected_markers", sensor_qos);
    rej_pub1_ = this->create_publisher<sensor_msgs::msg::Image>("~/cam1/rejected_markers", sensor_qos);
    img_pub2_ = this->create_publisher<sensor_msgs::msg::Image>("~/cam2/detected_markers", sensor_qos);
    rej_pub2_ = this->create_publisher<sensor_msgs::msg::Image>("~/cam2/rejected_markers", sensor_qos);

    // ---- Single window for both cameras ----
    if (enable_display_) {
      try {
        cv::namedWindow("ArUco Detection (Cam1 + Cam2)", cv::WINDOW_NORMAL);
      } catch (const cv::Exception &) {
        RCLCPP_WARN(this->get_logger(), "Failed to create OpenCV window. Use rqt_image_view to see outputs.");
      }
    }

    RCLCPP_INFO(this->get_logger(), "Detector ready:\n  cam1: %s\n  cam2: %s",
                image_topic1_.c_str(), image_topic2_.c_str());
  }

  ~ArucoDetectorSingle() override {
    if (enable_display_) {
      try { cv::destroyAllWindows(); } catch (...) {}
    }
  }

private:
  void initializeCameraParameters(cv::Mat &K, cv::Mat &D) {
    // Placeholder K (updated from CameraInfo before processing)
    float fx = static_cast<float>(width_);
    float fy = static_cast<float>(width_);
    float cx = static_cast<float>(width_) / 2.0f;
    float cy = static_cast<float>(height_) / 2.0f;
    K = (cv::Mat_<float>(3, 3) << fx, 0, cx, 0, fy, cy, 0, 0, 1);
    D = cv::Mat::zeros(5, 1, CV_32F);
  }

  bool isRotationMatrix(const cv::Mat &R) {
    cv::Mat Rt = R.t();
    cv::Mat shouldBeIdentity = Rt * R;
    cv::Mat I = cv::Mat::eye(3, 3, R.type());
    float n = static_cast<float>(cv::norm(I - shouldBeIdentity));
    return n < 1e-6f;
  }

  cv::Vec3f rotationMatrixToEulerAngles(const cv::Mat &R) {
    if (!isRotationMatrix(R)) return cv::Vec3f(0, 0, 0);
    float sy = std::sqrt(R.at<float>(0, 0) * R.at<float>(0, 0) + R.at<float>(1, 0) * R.at<float>(1, 0));
    bool singular = sy < 1e-6f;
    float x, y, z;
    if (!singular) {
      x = std::atan2(R.at<float>(2, 1), R.at<float>(2, 2));   // Roll
      y = std::atan2(-R.at<float>(2, 0), sy);                 // Pitch
      z = std::atan2(R.at<float>(1, 0), R.at<float>(0, 0));   // Yaw
    } else {
      x = std::atan2(-R.at<float>(1, 2), R.at<float>(1, 1));
      y = std::atan2(-R.at<float>(2, 0), sy);
      z = 0.0f;
    }
    return cv::Vec3f(x, y, z) * (180.0f / CV_PI);
  }

  static std::string cameraInfoTopic(const std::string &image_topic) {
    auto pos = image_topic.find_last_of('/');
    if (pos == std::string::npos) return image_topic + "/camera_info";
    return image_topic.substr(0, pos) + "/camera_info";
  }

  void cameraInfoCallback1(const sensor_msgs::msg::CameraInfo::SharedPtr msg) {
    camMatrix1_ = cv::Mat(3, 3, CV_32F);
    camMatrix1_.at<float>(0, 0) = static_cast<float>(msg->k[0]);
    camMatrix1_.at<float>(0, 1) = static_cast<float>(msg->k[1]);
    camMatrix1_.at<float>(0, 2) = static_cast<float>(msg->k[2]);
    camMatrix1_.at<float>(1, 0) = static_cast<float>(msg->k[3]);
    camMatrix1_.at<float>(1, 1) = static_cast<float>(msg->k[4]);
    camMatrix1_.at<float>(1, 2) = static_cast<float>(msg->k[5]);
    camMatrix1_.at<float>(2, 0) = static_cast<float>(msg->k[6]);
    camMatrix1_.at<float>(2, 1) = static_cast<float>(msg->k[7]);
    camMatrix1_.at<float>(2, 2) = static_cast<float>(msg->k[8]);

    distCoeffs1_ = cv::Mat::zeros(5, 1, CV_32F);
    for (size_t i = 0; i < 5 && i < msg->d.size(); ++i) distCoeffs1_.at<float>(i) = static_cast<float>(msg->d[i]);

    have_info1_ = true;
  }

  void cameraInfoCallback2(const sensor_msgs::msg::CameraInfo::SharedPtr msg) {
    camMatrix2_ = cv::Mat(3, 3, CV_32F);
    camMatrix2_.at<float>(0, 0) = static_cast<float>(msg->k[0]);
    camMatrix2_.at<float>(0, 1) = static_cast<float>(msg->k[1]);
    camMatrix2_.at<float>(0, 2) = static_cast<float>(msg->k[2]);
    camMatrix2_.at<float>(1, 0) = static_cast<float>(msg->k[3]);
    camMatrix2_.at<float>(1, 1) = static_cast<float>(msg->k[4]);
    camMatrix2_.at<float>(1, 2) = static_cast<float>(msg->k[5]);
    camMatrix2_.at<float>(2, 0) = static_cast<float>(msg->k[6]);
    camMatrix2_.at<float>(2, 1) = static_cast<float>(msg->k[7]);
    camMatrix2_.at<float>(2, 2) = static_cast<float>(msg->k[8]);

    distCoeffs2_ = cv::Mat::zeros(5, 1, CV_32F);
    for (size_t i = 0; i < 5 && i < msg->d.size(); ++i) distCoeffs2_.at<float>(i) = static_cast<float>(msg->d[i]);

    have_info2_ = true;
  }

  void imageCallback1(const sensor_msgs::msg::Image::SharedPtr msg) {
    if (!have_info1_) return; // wait for intrinsics
    if (shouldProcess()) {
      processOneCamera(msg, camMatrix1_, distCoeffs1_, "cam1",
                       img_pub1_, rej_pub1_, outputImage1_);
    }
  }

  void imageCallback2(const sensor_msgs::msg::Image::SharedPtr msg) {
    if (!have_info2_) return; // wait for intrinsics
    if (shouldProcess()) {
      processOneCamera(msg, camMatrix2_, distCoeffs2_, "cam2",
                       img_pub2_, rej_pub2_, outputImage2_);
    }
  }

  bool shouldProcess() {
    auto now = this->now();
    double elapsed = (now - last_process_time_).seconds();
    double period = 1.0 / process_rate_;
    if (elapsed >= period) {
      last_process_time_ = now;
      return true;
    }
    return false;
  }

  // === Detection + pose (no cube; slightly longer axes) ===
  void processOneCamera(const sensor_msgs::msg::Image::SharedPtr &msg,
                        const cv::Mat &K, const cv::Mat &D,
                        const std::string &cam_name,
                        const rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr &img_pub,
                        const rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr &rej_pub,
                        cv::Mat &output_storage)
  {
    cv::Mat frame;
    try {
      frame = cv_bridge::toCvShare(msg, "bgr8")->image.clone();
    } catch (cv_bridge::Exception &) {
      RCLCPP_WARN(this->get_logger(), "Failed to convert image for %s", cam_name.c_str());
      return;
    }
    if (frame.empty()) {
      RCLCPP_WARN(this->get_logger(), "Empty image received for %s", cam_name.c_str());
      return;
    }

    // Resize input image to (width_, height_) to preserve behavior
    cv::Mat resized_frame;
    if (frame.cols != width_ || frame.rows != height_) {
      cv::resize(frame, resized_frame, cv::Size(width_, height_), 0, 0, cv::INTER_AREA);
    } else {
      resized_frame = frame;
    }

    // Scale intrinsics to match resized image size
    const double sx = static_cast<double>(resized_frame.cols) / static_cast<double>(msg->width);
    const double sy = static_cast<double>(resized_frame.rows) / static_cast<double>(msg->height);
    cv::Mat K_scaled = K.clone();
    K_scaled.at<float>(0,0) *= static_cast<float>(sx); // fx
    K_scaled.at<float>(0,2) *= static_cast<float>(sx); // cx
    K_scaled.at<float>(1,1) *= static_cast<float>(sy); // fy
    K_scaled.at<float>(1,2) *= static_cast<float>(sy); // cy

    cv::Mat gray;
    try {
      cv::cvtColor(resized_frame, gray, cv::COLOR_BGR2GRAY);
    } catch (const cv::Exception &) {
      RCLCPP_WARN(this->get_logger(), "Failed to convert to grayscale for %s", cam_name.c_str());
      return;
    }

    // Collect across all dictionaries
    std::vector<std::vector<cv::Point2f>> all_corners;
    std::vector<int> all_ids;
    std::vector<std::vector<cv::Point2f>> all_rejected;

    for (auto dict_enum : dict_enums_) {
      try {
        cv::Ptr<cv::aruco::Dictionary> dict = cv::aruco::getPredefinedDictionary(dict_enum);

#if (CV_VERSION_MAJOR > 4) || (CV_VERSION_MAJOR == 4 && CV_VERSION_MINOR >= 7)
        // New API using ArucoDetector (takes params by value)
        std::vector<std::vector<cv::Point2f>> corners, rejected;
        std::vector<int> ids;
        cv::aruco::ArucoDetector(dict, *parameters_).detectMarkers(gray, corners, ids, rejected);
#else
        // Fallback for older OpenCV: needs Ptr<DetectorParameters>
        std::vector<std::vector<cv::Point2f>> corners, rejected;
        std::vector<int> ids;
        cv::aruco::detectMarkers(gray, dict, corners, ids, parameters_, rejected);
#endif
        if (!ids.empty()) {
          all_ids.insert(all_ids.end(), ids.begin(), ids.end());
          all_corners.insert(all_corners.end(), corners.begin(), corners.end());
        }
        if (!rejected.empty()) {
          all_rejected.insert(all_rejected.end(), rejected.begin(), rejected.end());
        }
      } catch (const cv::Exception &e) {
        RCLCPP_WARN(this->get_logger(), "ArUco detection failed on %s: %s", cam_name.c_str(), e.what());
      }
    }

    // Output image to draw
    cv::Mat outputImage = resized_frame;

    // Draw rejected candidates (wireframe red) if any
    if (!all_rejected.empty()) {
      for (const auto &rej : all_rejected) {
        std::vector<cv::Point> poly;
        poly.reserve(rej.size());
        for (const auto &p : rej) poly.emplace_back(static_cast<int>(p.x), static_cast<int>(p.y));
        cv::polylines(outputImage, std::vector<std::vector<cv::Point>>{poly}, true, cv::Scalar(0, 0, 255), 1);
      }
    }

    if (!all_ids.empty()) {
      // Draw detected markers (standard green boxes with ids)
      try {
        cv::aruco::drawDetectedMarkers(outputImage, all_corners, all_ids);
      } catch (...) {
        // Ignore drawing failure
      }

      // Estimate pose for each marker
      std::vector<cv::Vec3d> rvecs, tvecs;
      try {
        cv::aruco::estimatePoseSingleMarkers(all_corners, marker_length_, K_scaled, D, rvecs, tvecs);
      } catch (const cv::Exception &e) {
        RCLCPP_WARN(this->get_logger(), "Pose estimation failed for %s: %s", cam_name.c_str(), e.what());
      }

      // Draw axes (slightly longer: 0.7 * marker_length_)
      const double axis_len = marker_length_ * 0.7;

      for (size_t i = 0; i < all_ids.size() && i < rvecs.size() && i < tvecs.size(); ++i) {
        try {
          cv::drawFrameAxes(outputImage, K_scaled, D, rvecs[i], tvecs[i], axis_len*2);
        } catch (...) {}

        // Compute center for text
        cv::Point2f center(0,0);
        for (const auto &p : all_corners[i]) center += p;
        center *= 1.0f / 4.0f;

        // Euler display
        try {
          cv::Mat R;
          cv::Rodrigues(rvecs[i], R);
          cv::Mat R32f; R.convertTo(R32f, CV_32F);
          cv::Vec3f eul = rotationMatrixToEulerAngles(R32f);
          cv::putText(outputImage, "ID: " + std::to_string(all_ids[i]),
                      cv::Point(static_cast<int>(center.x), static_cast<int>(center.y - 20)),
                      cv::FONT_HERSHEY_PLAIN, 0.8, cv::Scalar(0, 255, 255), 1);
          cv::putText(outputImage, "Roll: "  + cv::format("%.1f", eul[0]),
                      cv::Point(static_cast<int>(center.x), static_cast<int>(center.y)),
                      cv::FONT_HERSHEY_PLAIN, 0.8, cv::Scalar(255,255,0), 1);
          cv::putText(outputImage, "Pitch: " + cv::format("%.1f", eul[1]),
                      cv::Point(static_cast<int>(center.x), static_cast<int>(center.y + 20)),
                      cv::FONT_HERSHEY_PLAIN, 0.8, cv::Scalar(255,255,0), 1);
          cv::putText(outputImage, "Yaw: "   + cv::format("%.1f", eul[2]),
                      cv::Point(static_cast<int>(center.x), static_cast<int>(center.y + 40)),
                      cv::FONT_HERSHEY_PLAIN, 0.8, cv::Scalar(255,255,0), 1);
        } catch (...) {}

        // --- TF broadcast (marker pose in "world" frame) ---
        try {
          geometry_msgs::msg::TransformStamped tf;
          tf.header.stamp = this->now();
          tf.header.frame_id = "world"; // change if you want camera frame instead
          tf.child_frame_id = "aruco_" + std::to_string(all_ids[i]);
          tf.transform.translation.x = tvecs[i][0];
          tf.transform.translation.y = tvecs[i][1];
          tf.transform.translation.z = tvecs[i][2];

          cv::Mat Rcv;
          cv::Rodrigues(rvecs[i], Rcv);
          cv::Mat R64; Rcv.convertTo(R64, CV_64F);
          Eigen::Matrix3d Re;
          for (int r=0; r<3; ++r) for (int c=0; c<3; ++c) Re(r,c) = R64.at<double>(r,c);
          Eigen::Quaterniond q(Re);
          tf.transform.rotation.x = q.x();
          tf.transform.rotation.y = q.y();
          tf.transform.rotation.z = q.z();
          tf.transform.rotation.w = q.w();

          tf_broadcaster_->sendTransform(tf);
        } catch (...) {}
      }
    }

    // Publish rejected/debug image (same output)
    try {
      auto msg_out_rej = cv_bridge::CvImage(std_msgs::msg::Header(), "bgr8", outputImage).toImageMsg();
      msg_out_rej->header = msg->header;
      rej_pub->publish(*msg_out_rej);
    } catch (...) {}

    // Publish detected output
    try {
      auto msg_out = cv_bridge::CvImage(std_msgs::msg::Header(), "bgr8", outputImage).toImageMsg();
      msg_out->header = msg->header;
      img_pub->publish(*msg_out);
    } catch (cv_bridge::Exception &) {
      RCLCPP_WARN(this->get_logger(), "Failed to publish detected image for %s", cam_name.c_str());
    }

    // Save for on-screen mosaic
    output_storage = outputImage;

    if (enable_display_ && !outputImage1_.empty() && !outputImage2_.empty()) {
      try {
        cv::Mat img1, img2;
        int display_width = width_ / 2;
        int display_height = height_ / 2;
        cv::resize(outputImage1_, img1, cv::Size(display_width, display_height), 0, 0, cv::INTER_NEAREST);
        cv::resize(outputImage2_, img2, cv::Size(display_width, display_height), 0, 0, cv::INTER_NEAREST);

        cv::putText(img1, "Camera 1", cv::Point(10, 20), cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 255, 0), 1);
        cv::putText(img2, "Camera 2", cv::Point(10, 20), cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 255, 0), 1);

        cv::Mat combined;
        cv::hconcat(img1, img2, combined);

        cv::imshow("ArUco Detection (Cam1 + Cam2)", combined);
        cv::waitKey(1);
      } catch (const cv::Exception &e) {
        RCLCPP_WARN(this->get_logger(), "Failed to display combined image: %s", e.what());
      }
    }
  }

  // ---- Members ----
  std::string image_topic1_, image_topic2_;
  double marker_length_;
  int width_, height_;
  double process_rate_;
  bool enable_display_;

  rclcpp::Subscription<sensor_msgs::msg::CameraInfo>::SharedPtr camera_info_sub1_;
  rclcpp::Subscription<sensor_msgs::msg::CameraInfo>::SharedPtr camera_info_sub2_;
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr image_sub1_;
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr image_sub2_;
  rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr img_pub1_;
  rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr rej_pub1_;
  rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr img_pub2_;
  rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr rej_pub2_;
  std::shared_ptr<tf2_ros::TransformBroadcaster> tf_broadcaster_;

  cv::Mat camMatrix1_, distCoeffs1_;
  cv::Mat camMatrix2_, distCoeffs2_;
  cv::Mat outputImage1_, outputImage2_;
  cv::Ptr<cv::aruco::DetectorParameters> parameters_;
  std::vector<int> dict_enums_;
  rclcpp::Time last_process_time_;
  bool have_info1_, have_info2_;
};

int main(int argc, char **argv) {
  rclcpp::init(argc, argv);
  auto node = std::make_shared<ArucoDetectorSingle>();
  try {
    rclcpp::spin(node);
  } catch (const std::exception &) {}
  rclcpp::shutdown();
  return 0;
}
