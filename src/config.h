#pragma once
#include <string>
#include <vector>

struct DetectionArea {
  std::string name;
  int x = 0;
  int y = 0;
};

struct Config {
  std::string rtsp_url;
  std::string model_path = "/opt/rtspdetect/models/yolo26s.onnx";

  bool bird_species_enabled = true;
  std::string bird_species_model_path = "/opt/rtspdetect/models/bird-species-eu-nw.onnx";
  std::string bird_species_metadata_path = "/opt/rtspdetect/models/bird-species-eu-nw-metadata.json";
  float bird_species_confidence_threshold = 0.80f;

  bool mqtt_enabled = true;
  std::string mqtt_host = "127.0.0.1";
  int mqtt_port = 1883;
  std::string mqtt_username;
  std::string mqtt_password;
  std::string mqtt_client_id = "rtspdetect";
  std::string discovery_prefix = "homeassistant";
  std::string device_id = "rtspdetect";
  std::string device_name = "RTSP Stream ONNX Detector";
  std::string base_topic = "rtspdetect";

  int cooldown_seconds = 30;
  int frame_skip = 2;
  int reconnect_seconds = 5;

  int input_width = 640;
  int input_height = 640;
  int area_width = 640;
  int area_height = 480;
  std::vector<DetectionArea> areas;

  float confidence_threshold = 0.35f;

  // Retained so older config.ini files continue to parse. YOLO26 end-to-end
  // output already has NMS applied, so nms_threshold is not used by Detector.
  float nms_threshold = 0.45f;

  bool publish_initial_off = true;
  bool use_tcp = true;
  int rtsp_timeout_seconds = 10;

  static Config load(const std::string& path);
};
