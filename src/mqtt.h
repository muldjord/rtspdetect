#pragma once
#include "config.hpp"
#include "detector.hpp"
#include <mosquitto.h>
#include <string>

class Mqtt {
public:
    explicit Mqtt(const Config& cfg);
    ~Mqtt();
    bool connect();
    void publishAnimalDetected(const AnimalDetection& detection);
private:
    const Config& cfg_;
    mosquitto* client_ = nullptr;
    std::string eventTopic() const;
    std::string detailsTopic() const;
    void publishDiscovery();
};
