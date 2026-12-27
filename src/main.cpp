#include "config.hpp"
#include "detector.hpp"
#include "mqtt.hpp"
#include "video.hpp"

#include <chrono>
#include <csignal>
#include <iostream>
#include <thread>

static volatile std::sig_atomic_t running=1;
static void stopHandler(int){running=0;}

int main(int argc,char** argv) {
  const std::string configPath=argc>1?argv[1]:"/etc/raspi-animal-detect/config.ini";

  std::signal(SIGINT,stopHandler);
  std::signal(SIGTERM,stopHandler);

  try {
    Config cfg=Config::load(configPath);
    Detector detector(cfg);
    Mqtt mqtt(cfg);

    while(running && !mqtt.connect()) {
      std::this_thread::sleep_for(std::chrono::seconds(cfg.reconnect_seconds));
    }

    if(!running) {
      return 0;
    }

    Video video(cfg);

    auto lastTrigger=std::chrono::steady_clock::time_point::min();
    unsigned long frameNo=0;

    while(running) {
      if(!video.open()) {
	std::this_thread::sleep_for(std::chrono::seconds(cfg.reconnect_seconds));
	continue;
      }
      printf("RTSP stream connected!\n");
      cv::Mat frame;

      while(running && video.read(frame)) {
	if((frameNo++ % static_cast<unsigned long>(cfg.frame_skip))!=0) continue;
	continue;
	AnimalDetection detection=detector.detectAnimal(frame);
	if(detection.found) {
	  auto now=std::chrono::steady_clock::now();
	  if(lastTrigger==std::chrono::steady_clock::time_point::min() ||
	     std::chrono::duration_cast<std::chrono::seconds>(now-lastTrigger).count()>=cfg.cooldown_seconds) {
	    // Only run the more expensive species model for a bird event that will be published.
	    if(detection.animal=="bird") {
	      detector.identifyBirdSpecies(frame,detection);
	    }
	    if(detection.animal=="bird" ||
	       detection.animal=="cat") {
	      mqtt.publishAnimalDetected(detection);
	    }
	    lastTrigger=now;
	    printf("Animal detected: %s (confidence: %f, area: %s)\n", detection.animal.c_str(), detection.confidence, detection.area.c_str());
	    if(!detection.species.empty())
	      printf("  Species: %s (confidence: %f)\n", detection.species.c_str(), detection.speciesConfidence);
	  }
	}
      }
      video.close();
      if(running) {
	printf("RTSP stream ended, reconnecting...\n");
	std::this_thread::sleep_for(std::chrono::seconds(cfg.reconnect_seconds));
      }
    }
  } catch(const std::exception& e) {
    std::cerr<<"Fatal: "<<e.what()<<"\\n";
    return 1;
  }
  return 0;
}
