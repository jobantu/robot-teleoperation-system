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

class ArucoDetectorDouble : public rclcpp::Node {
public:
  ArucoDetectorDouble()
  : Node("aruco_detector_double"),
    tf_broadcaster_(std::make_shared<tf2_ros::TransformBroadcaster>(this)),
    last_process_time_(this->now())
  {
    // ---- Parameters ----
    this->declare_parameter<std::string>("image_topic3", "/camera3/image_raw");
    this->declare_parameter<std::string>("image_topic4", "/camera4/image_raw");
    this->declare_parameter<double>("marker_length", 0.1);
    this->declare_parameter<int>("width", 1280);
    this->declare_parameter<int>("height", 720);
    this->declare_parameter<double>("process_rate", 60.0);
    this->declare_parameter<bool>("enable_display", true);

    image_topic3_ = this->get_parameter("image_topic3").as_string();
    image_topic4_ = this->get_parameter("image_topic4").as_string();
    marker_length_ = this->get_parameter("marker_length").as_double();
    width_ = this->get_parameter("width").as_int();
    height_ = this->get_parameter("height").as_int();
    process_rate_ = this->get_parameter("process_rate").as_double();
    enable_display_ = this->get_parameter("enable_display").as_bool();

    // ---- Initialize intrinsics ----
    initializeCameraParameters(camMatrix3_, distCoeffs3_);
    initializeCameraParameters(camMatrix4_, distCoeffs4_);

    // ---- ArUco detector parameters (optimized for speed) ----
    detector_params_ = cv::aruco::DetectorParameters::create();
    detector_params_->adaptiveThreshWinSizeMin = 7;
    detector_params_->adaptiveThreshWinSizeMax = 23;
    detector_params_->adaptiveThreshWinSizeStep = 8;
    detector_params_->adaptiveThreshConstant = 7.0;
    detector_params_->cornerRefinementMethod = cv::aruco::CORNER_REFINE_NONE;
    detector_params_->minMarkerPerimeterRate = 0.03;
    detector_params_->maxMarkerPerimeterRate = 4.0;
    detector_params_->polygonalApproxAccuracyRate = 0.15;
    detector_params_->minCornerDistanceRate = 0.05;

    // ---- Reduced dictionary set ----
    dictionaries_ = {
      cv::aruco::getPredefinedDictionary(cv::aruco::DICT_4X4_50),
      cv::aruco::getPredefinedDictionary(cv::aruco::DICT_5X5_100)
    };

    // ---- QoS: use SensorDataQoS for Gazebo bridges ----
    auto sensor_qos = rclcpp::SensorDataQoS();

    // ---- Subscriptions ----
    camera_info_sub3_ = this->create_subscription<sensor_msgs::msg::CameraInfo>(
      cameraInfoTopic(image_topic3_), sensor_qos,
      std::bind(&ArucoDetectorDouble::cameraInfoCallback3, this, std::placeholders::_1));
    image_sub3_ = this->create_subscription<sensor_msgs::msg::Image>(
      image_topic3_, sensor_qos,
      std::bind(&ArucoDetectorDouble::imageCallback3, this, std::placeholders::_1));

    camera_info_sub4_ = this->create_subscription<sensor_msgs::msg::CameraInfo>(
      cameraInfoTopic(image_topic4_), sensor_qos,
      std::bind(&ArucoDetectorDouble::cameraInfoCallback4, this, std::placeholders::_1));
    image_sub4_ = this->create_subscription<sensor_msgs::msg::Image>(
      image_topic4_, sensor_qos,
      std::bind(&ArucoDetectorDouble::imageCallback4, this, std::placeholders::_1));

    // ---- Publishers ----
    img_pub3_ = this->create_publisher<sensor_msgs::msg::Image>("~/cam3/detected_markers", sensor_qos);
    rej_pub3_ = this->create_publisher<sensor_msgs::msg::Image>("~/cam3/rejected_markers", sensor_qos);
    img_pub4_ = this->create_publisher<sensor_msgs::msg::Image>("~/cam4/detected_markers", sensor_qos);
    rej_pub4_ = this->create_publisher<sensor_msgs::msg::Image>("~/cam4/rejected_markers", sensor_qos);

    // ---- Single window for both cameras ----
    if (enable_display_) {
      try {
        cv::namedWindow("ArUco Detection (Cam3 + Cam4)", cv::WINDOW_NORMAL);
      } catch (const cv::Exception &) {
        RCLCPP_WARN(this->get_logger(), "Failed to create OpenCV window. Use rqt_image_view to see outputs.");
      }
    }

    RCLCPP_INFO(this->get_logger(), "Detector ready:\n  cam3: %s\n  cam4: %s",
                image_topic3_.c_str(), image_topic4_.c_str());
  }

  ~ArucoDetectorDouble() override {
    if (enable_display_) {
      try { cv::destroyAllWindows(); } catch (...) {}
    }
  }

private:
  void initializeCameraParameters(cv::Mat &K, cv::Mat &D) {
    float fx = width_;
    float fy = width_;
    float cx = width_ / 2.0f;
    float cy = height_ / 2.0f;
    K = (cv::Mat_<float>(3, 3) << fx, 0, cx, 0, fy, cy, 0, 0, 1);
    D = cv::Mat::zeros(5, 1, CV_32F);
  }

  bool isRotationMatrix(const cv::Mat &R) {
    cv::Mat Rt = R.t();
    cv::Mat shouldBeIdentity = Rt * R;
    cv::Mat I = cv::Mat::eye(3, 3, R.type());
    float n = cv::norm(I, shouldBeIdentity, cv::NORM_INF);
    return n < 1e-6;
  }

  cv::Vec3f rotationMatrixToEulerAngles(const cv::Mat &R) {
    if (!isRotationMatrix(R)) {
      return cv::Vec3f(0, 0, 0);
    }
    float sy = std::sqrt(R.at<float>(0, 0) * R.at<float>(0, 0) + R.at<float>(1, 0) * R.at<float>(1, 0));
    bool singular = sy < 1e-6;
    float x, y, z;
    if (!singular) {
      x = std::atan2(R.at<float>(2, 1), R.at<float>(2, 2));
      y = std::atan2(-R.at<float>(2, 0), sy);
      z = std::atan2(R.at<float>(1, 0), R.at<float>(0, 0));
    } else {
      x = std::atan2(-R.at<float>(1, 2), R.at<float>(1, 1));
      y = std::atan2(-R.at<float>(2, 0), sy);
      z = 0;
    }
    return cv::Vec3f(x, y, z) * (180.0f / CV_PI);
  }

  static std::string cameraInfoTopic(const std::string &image_topic) {
    auto pos = image_topic.find_last_of('/');
    if (pos == std::string::npos) return image_topic + "/camera_info";
    return image_topic.substr(0, pos) + "/camera_info";
  }

  void cameraInfoCallback3(const sensor_msgs::msg::CameraInfo::SharedPtr msg) {
    camMatrix3_ = cv::Mat(3, 3, CV_32F);
    camMatrix3_.at<float>(0, 0) = msg->k[0];
    camMatrix3_.at<float>(0, 2) = msg->k[2];
    camMatrix3_.at<float>(1, 1) = msg->k[4];
    camMatrix3_.at<float>(1, 2) = msg->k[5];
    camMatrix3_.at<float>(2, 2) = 1.0f;
    distCoeffs3_ = cv::Mat(5, 1, CV_32F);
    for (size_t i = 0; i < 5 && i < msg->d.size(); ++i) distCoeffs3_.at<float>(i) = msg->d[i];
  }

  void cameraInfoCallback4(const sensor_msgs::msg::CameraInfo::SharedPtr msg) {
    camMatrix4_ = cv::Mat(3, 3, CV_32F);
    camMatrix4_.at<float>(0, 0) = msg->k[0];
    camMatrix4_.at<float>(0, 2) = msg->k[2];
    camMatrix4_.at<float>(1, 1) = msg->k[4];
    camMatrix4_.at<float>(1, 2) = msg->k[5];
    camMatrix4_.at<float>(2, 2) = 1.0f;
    distCoeffs4_ = cv::Mat(5, 1, CV_32F);
    for (size_t i = 0; i < 5 && i < msg->d.size(); ++i) distCoeffs4_.at<float>(i) = msg->d[i];
  }

  void imageCallback3(const sensor_msgs::msg::Image::SharedPtr msg) {
    if (shouldProcess()) {
      processOneCamera(msg, camMatrix3_, distCoeffs3_, dictionaries_, detector_params_,
                       img_pub3_, rej_pub3_, "cam3", outputImage3_);
    }
  }

  void imageCallback4(const sensor_msgs::msg::Image::SharedPtr msg) {
    if (shouldProcess()) {
      processOneCamera(msg, camMatrix4_, distCoeffs4_, dictionaries_, detector_params_,
                       img_pub4_, rej_pub4_, "cam4", outputImage4_);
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

  void processOneCamera(const sensor_msgs::msg::Image::SharedPtr &msg,
                        const cv::Mat &K, const cv::Mat &D,
                        const std::vector<cv::Ptr<cv::aruco::Dictionary>> &dicts,
                        const cv::Ptr<cv::aruco::DetectorParameters> &det_params,
                        const rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr &img_pub,
                        const rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr &rej_pub,
                        const std::string &cam_name,
                        cv::Mat &output_storage)
  {
    cv::Mat frame;
    try {
      frame = cv_bridge::toCvShare(msg, "bgr8")->image;
    } catch (cv_bridge::Exception &) {
      RCLCPP_WARN(this->get_logger(), "Failed to convert image for %s", cam_name.c_str());
      return;
    }
    if (frame.empty()) {
      RCLCPP_WARN(this->get_logger(), "Empty image received for %s", cam_name.c_str());
      return;
    }

    // Resize input image
    cv::Mat resized_frame;
    cv::resize(frame, resized_frame, cv::Size(width_, height_), 0, 0, cv::INTER_AREA);

    cv::Mat gray;
    try {
      cv::cvtColor(resized_frame, gray, cv::COLOR_BGR2GRAY);
    } catch (const cv::Exception &) {
      RCLCPP_WARN(this->get_logger(), "Failed to convert to grayscale for %s", cam_name.c_str());
      return;
    }

    std::vector<std::vector<cv::Point2f>> all_corners;
    std::vector<int> all_ids;
    std::vector<std::vector<cv::Point2f>> all_rejected;

    for (size_t i = 0; i < dicts.size(); ++i) {
      try {
        std::vector<std::vector<cv::Point2f>> corners, rejected;
        std::vector<int> ids;
        cv::aruco::detectMarkers(gray, dicts[i], corners, ids, det_params, rejected);

        if (!ids.empty()) {
          all_corners.insert(all_corners.end(), corners.begin(), corners.end());
          all_ids.insert(all_ids.end(), ids.begin(), ids.end());
        }
        if (!rejected.empty()) {
          all_rejected.insert(all_rejected.end(), rejected.begin(), rejected.end());
        }
      } catch (const cv::Exception &) {
        RCLCPP_WARN(this->get_logger(), "ArUco detection failed for dictionary %zu on %s", i, cam_name.c_str());
        continue;
      }
    }

    if (all_ids.empty() && all_rejected.empty()) {
      output_storage = resized_frame;
      return;
    }

    cv::Mat outputImage = resized_frame;

    if (!all_ids.empty()) {
      std::vector<cv::Vec3d> rvecs, tvecs;
      try {
        cv::aruco::estimatePoseSingleMarkers(all_corners, marker_length_, K, D, rvecs, tvecs);
        cv::aruco::drawDetectedMarkers(outputImage, all_corners, all_ids, cv::Scalar(0, 255, 0));

        for (size_t i = 0; i < all_ids.size(); ++i) {
          cv::drawFrameAxes(outputImage, K, D, rvecs[i], tvecs[i], marker_length_ * 1.705);

          cv::Point2f center(0, 0);
          for (const auto &p : all_corners[i]) center += p;
          center /= 4.0f;

          cv::putText(outputImage, "ID: " + std::to_string(all_ids[i]),
                      cv::Point(center.x, center.y - 20),
                      cv::FONT_HERSHEY_PLAIN, 0.8, cv::Scalar(0, 255, 255), 1);

          cv::Mat Rcv;
          cv::Rodrigues(rvecs[i], Rcv);
          cv::Mat R32f; Rcv.convertTo(R32f, CV_32F);
          cv::Vec3f euler = rotationMatrixToEulerAngles(R32f);
          cv::putText(outputImage, "Roll: "  + std::to_string(euler[0]).substr(0, 4),
                      cv::Point(center.x, center.y),       cv::FONT_HERSHEY_PLAIN, 0.8, cv::Scalar(255,255,0), 1);
          cv::putText(outputImage, "Pitch: " + std::to_string(euler[1]).substr(0, 4),
                      cv::Point(center.x, center.y + 20),  cv::FONT_HERSHEY_PLAIN, 0.8, cv::Scalar(255,255,0), 1);
          cv::putText(outputImage, "Yaw: "   + std::to_string(euler[2]).substr(0, 4),
                      cv::Point(center.x, center.y + 40),  cv::FONT_HERSHEY_PLAIN, 0.8, cv::Scalar(255,255,0), 1);

          geometry_msgs::msg::TransformStamped transformStamped;
          transformStamped.header.stamp = this->now();
          transformStamped.header.frame_id = "world";
          transformStamped.child_frame_id = "aruco_" + std::to_string(all_ids[i]);
          transformStamped.transform.translation.x = tvecs[i][0];
          transformStamped.transform.translation.y = tvecs[i][1];
          transformStamped.transform.translation.z = tvecs[i][2];

          cv::Mat R64; Rcv.convertTo(R64, CV_64F);
          Eigen::Matrix3d rotation;
          for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 3; ++col)
              rotation(row, col) = R64.at<double>(row, col);
          Eigen::Quaterniond quaternion(rotation);
          transformStamped.transform.rotation.x = quaternion.x();
          transformStamped.transform.rotation.y = quaternion.y();
          transformStamped.transform.rotation.z = quaternion.z();
          transformStamped.transform.rotation.w = quaternion.w();

          tf_broadcaster_->sendTransform(transformStamped);
        }
      } catch (const cv::Exception &) {
        RCLCPP_WARN(this->get_logger(), "Pose estimation failed for %s", cam_name.c_str());
      }
    }

    if (!all_rejected.empty()) {
      try {
        cv::aruco::drawDetectedMarkers(outputImage, all_rejected, cv::noArray(), cv::Scalar(0, 0, 255));
        auto msg_out = cv_bridge::CvImage(std_msgs::msg::Header(), "bgr8", outputImage).toImageMsg();
        msg_out->header = msg->header;
        rej_pub->publish(*msg_out);
      } catch (cv_bridge::Exception &) {
        RCLCPP_WARN(this->get_logger(), "Failed to publish rejected image for %s", cam_name.c_str());
      }
    }

    try {
      auto msg_out = cv_bridge::CvImage(std_msgs::msg::Header(), "bgr8", outputImage).toImageMsg();
      msg_out->header = msg->header;
      img_pub->publish(*msg_out);
    } catch (cv_bridge::Exception &) {
      RCLCPP_WARN(this->get_logger(), "Failed to publish detected image for %s", cam_name.c_str());
    }

    output_storage = outputImage;

    if (enable_display_ && !outputImage3_.empty() && !outputImage4_.empty()) {
      try {
        cv::Mat img3, img4;
        int display_width = width_ / 2;
        int display_height = height_ / 2;
        cv::resize(outputImage3_, img3, cv::Size(display_width, display_height), 0, 0, cv::INTER_AREA);
        cv::resize(outputImage4_, img4, cv::Size(display_width, display_height), 0, 0, cv::INTER_AREA);

        cv::putText(img3, "Camera 3", cv::Point(10, 20), cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 255, 0), 1);
        cv::putText(img4, "Camera 4", cv::Point(10, 20), cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 255, 0), 1);

        cv::Mat combined;
        cv::hconcat(img3, img4, combined);

        cv::imshow("ArUco Detection (Cam3 + Cam4)", combined);
        cv::waitKey(1);
      } catch (const cv::Exception &e) {
        RCLCPP_WARN(this->get_logger(), "Failed to display combined image: %s", e.what());
      }
    }
  }

  std::string image_topic3_, image_topic4_;
  double marker_length_;
  int width_, height_;
  double process_rate_;
  bool enable_display_;
  rclcpp::Subscription<sensor_msgs::msg::CameraInfo>::SharedPtr camera_info_sub3_;
  rclcpp::Subscription<sensor_msgs::msg::CameraInfo>::SharedPtr camera_info_sub4_;
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr image_sub3_;
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr image_sub4_;
  rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr img_pub3_;
  rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr rej_pub3_;
  rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr img_pub4_;
  rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr rej_pub4_;
  std::shared_ptr<tf2_ros::TransformBroadcaster> tf_broadcaster_;
  cv::Mat camMatrix3_, distCoeffs3_;
  cv::Mat camMatrix4_, distCoeffs4_;
  cv::Mat outputImage3_, outputImage4_;
  cv::Ptr<cv::aruco::DetectorParameters> detector_params_;
  std::vector<cv::Ptr<cv::aruco::Dictionary>> dictionaries_;
  rclcpp::Time last_process_time_;
};

int main(int argc, char **argv) {
  rclcpp::init(argc, argv);
  auto node = std::make_shared<ArucoDetectorDouble>();
  try {
    rclcpp::spin(node);
  } catch (const std::exception &) {}
  rclcpp::shutdown();
  return 0;
}