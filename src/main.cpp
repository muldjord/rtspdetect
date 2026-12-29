#include "config.h"
#include "detector.h"
#include "motion_detector.h"
#include "mqtt.h"
#include "video.h"
#include "yolomapping.h"

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <iostream>
#include <thread>

static volatile std::sig_atomic_t running = 1;
static void stopHandler(int) { running = 0; }

int main(int argc, char** argv) {
  const std::string configPath =
    argc > 1 ? argv[1] : "/etc/rtspdetect/config.ini";

  std::signal(SIGINT, stopHandler);
  std::signal(SIGTERM, stopHandler);

  try {
    Config cfg = Config::load(configPath);
    Detector detector(cfg);
    MotionDetector motionDetector(cfg);
    Mqtt mqtt(cfg);

    while(running && cfg.mqtt_enabled && !mqtt.connect()) {
      std::this_thread::sleep_for(
				  std::chrono::seconds(cfg.rtsp_reconnect_seconds));
    }

    if(!running) return 0;

    Video video(cfg);
    auto lastTrigger = std::chrono::steady_clock::time_point::min();

    const unsigned long frameSkip =
      static_cast<unsigned long>(std::max(1, cfg.rtsp_frame_skip));

    unsigned long frameNo = 0;

    while(running) {
      if(!video.open()) {
        std::this_thread::sleep_for(std::chrono::seconds(cfg.rtsp_reconnect_seconds));
        continue;
      }

      std::printf("RTSP stream connected!\n");

      // Reset motion history after every reconnect.
      motionDetector.reset();

      // Start the frame-skip counter fresh for this connection.
      frameNo = 0;

      cv::Mat frame;

      while(running && video.read(frame)) {

        // Only process every Nth frame.
        if((frameNo++ % frameSkip) != 0) {
	  continue;
        }

        // Motion detection is the first processing step.
        // If no motion is found, skip YOLO and everything after it.
        if(cfg.motion_enabled) {
	  std::string motionArea;

	  if(!motionDetector.detect(frame, &motionArea)) {
	    continue;
	  }

	  std::printf("Motion detected in area '%s'. Running object detection.\n",
		      motionArea.c_str());
        }

        // Run YOLO on this sampled frame.
        std::vector<ObjectDetection> detectedObjects =
	  detector.detectObjects(frame);

        if(detectedObjects.empty()) {
	  continue;
        }

        // Keep the existing notification cooldown.
        const auto now = std::chrono::steady_clock::now();

        const bool cooldownElapsed =
	  lastTrigger == std::chrono::steady_clock::time_point::min() ||
	  std::chrono::duration_cast<std::chrono::seconds>(now - lastTrigger).count() >= cfg.detection_cooldown_seconds;

        if(!cooldownElapsed) {
	  continue;
        }

        // Identify bird species where applicable.
        for(auto &detectedObject : detectedObjects) {
	  if(YOLO_NAMES.at(detectedObject.class_id) == "bird") {
	    detector.identifyBirdSpecies(frame, detectedObject);
	  }
        }

        // Publish detections through MQTT.
        if(cfg.mqtt_enabled) {
	  mqtt.publishDetectedObjects(detectedObjects);
        }

        lastTrigger = now;

        // Log detections.
        for(auto &detectedObject : detectedObjects) {
	  std::printf("Object detected: type=%s, confidence=%f area=%s\n",
		      YOLO_NAMES.at(detectedObject.class_id).c_str(),
		      detectedObject.confidence,
		      detectedObject.area.c_str());

	  if(!detectedObject.species.empty()) {
	    std::printf("  Bird species: %s (confidence: %f)\n",
			detectedObject.species.c_str(),
			detectedObject.speciesConfidence);
	  }
        }
      }

      video.close();

      if(running) {
        std::printf("RTSP stream ended, reconnecting...\n");
        std::this_thread::sleep_for(
				    std::chrono::seconds(cfg.rtsp_reconnect_seconds));
      }
    }
  } catch (const std::exception& e) {
    std::cerr << "Fatal: " << e.what() << "\n";
    return 1;
  }

  return 0;
}
