#include "mqtt.hpp"

#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

static std::string jsonEscape(const std::string& input) {
    std::ostringstream out;

    for (unsigned char c : input) {
        switch (c) {
            case '"':  out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\b': out << "\\b"; break;
            case '\f': out << "\\f"; break;
            case '\n': out << "\\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;

            default:
                if (c < 0x20) {
                    const char* hex = "0123456789abcdef";
                    out << "\\u00"
                        << hex[(c >> 4) & 0xf]
                        << hex[c & 0xf];
                } else {
                    out << static_cast<char>(c);
                }
        }
    }

    return out.str();
}

Mqtt::Mqtt(const Config& cfg) : cfg_(cfg) {
    mosquitto_lib_init();

    client_ = mosquitto_new(cfg_.mqtt_client_id.c_str(), true, nullptr);

    if (!client_) {
        throw std::runtime_error("mosquitto_new failed");
    }

    if (!cfg_.mqtt_username.empty()) {
        mosquitto_username_pw_set(
            client_,
            cfg_.mqtt_username.c_str(),
            cfg_.mqtt_password.c_str()
        );
    }

    mosquitto_reconnect_delay_set(client_, 2, 30, true);
}

Mqtt::~Mqtt() {
    if (client_) {
        mosquitto_disconnect(client_);
        mosquitto_destroy(client_);
    }

    mosquitto_lib_cleanup();
}

std::string Mqtt::eventTopic() const {
    return cfg_.base_topic + "/event";
}

std::string Mqtt::detailsTopic() const {
    return cfg_.base_topic + "/details";
}

bool Mqtt::connect() {
    int rc = mosquitto_connect(
        client_,
        cfg_.mqtt_host.c_str(),
        cfg_.mqtt_port,
        30
    );

    if (rc != MOSQ_ERR_SUCCESS) {
        std::cerr << "MQTT connect failed: "
                  << mosquitto_strerror(rc) << "\n";
        return false;
    }

    mosquitto_loop_start(client_);

    publishDiscovery();

    if (cfg_.publish_initial_off) {
        const char* online = "online";

        mosquitto_publish(
            client_,
            nullptr,
            (cfg_.base_topic + "/availability").c_str(),
            6,
            online,
            1,
            true
        );
    }

    return true;
}

void Mqtt::publishDiscovery() {

    // Remove the previous MQTT device-trigger discovery configuration.
    const std::string oldTopic =
        cfg_.discovery_prefix +
        "/device_automation/" +
        cfg_.device_id +
        "_animal_detected/config";

    mosquitto_publish(
        client_,
        nullptr,
        oldTopic.c_str(),
        0,
        nullptr,
        1,
        true
    );

    // Register the new MQTT Event entity.
    const std::string discoveryTopic =
        cfg_.discovery_prefix +
        "/event/" +
        cfg_.device_id +
        "/animal_detection/config";

    const std::string payload =
        std::string("{")
        + "\"name\":\"Animal Detection\","
        + "\"unique_id\":\"" + jsonEscape(cfg_.device_id)
        + "_animal_detection\","
        + "\"state_topic\":\"" + jsonEscape(detailsTopic()) + "\","
        + "\"event_types\":[\"animal_detected\"],"
        + "\"icon\":\"mdi:paw\","
        + "\"device\":{"
            "\"identifiers\":[\"" + jsonEscape(cfg_.device_id) + "\"],"
            "\"name\":\"" + jsonEscape(cfg_.device_name) + "\","
            "\"manufacturer\":\"DIY\","
            "\"model\":\"C++ Animal Detector\","
            "\"sw_version\":\"1.0.0\""
        "}"
        "}";

    const int rc = mosquitto_publish(
        client_,
        nullptr,
        discoveryTopic.c_str(),
        static_cast<int>(payload.size()),
        payload.c_str(),
        1,
        true
    );

    if (rc != MOSQ_ERR_SUCCESS) {
        std::cerr << "MQTT discovery publish failed: "
                  << mosquitto_strerror(rc) << "\n";
    } else {
        std::cout << "Published Home Assistant MQTT Event discovery\n";
    }
}

void Mqtt::publishAnimalDetected(const AnimalDetection& detection) {

    // Preserve the original event topic and payload.
    const std::string eventPayload = "animal detected";

    int rc = mosquitto_publish(
        client_,
        nullptr,
        eventTopic().c_str(),
        static_cast<int>(eventPayload.size()),
        eventPayload.c_str(),
        0,
        false
    );

    if (rc != MOSQ_ERR_SUCCESS) {
        std::cerr << "MQTT event publish failed: "
                  << mosquitto_strerror(rc) << "\n";
    }

    // Publish the details, including the Home Assistant event type.
    std::ostringstream json;

    json << "{"
         << "\"event\":\"animal detected\","
         << "\"event_type\":\"animal_detected\","
         << "\"animal\":\"" << jsonEscape(detection.animal) << "\","
         << "\"confidence\":" << std::fixed << std::setprecision(3)
         << detection.confidence
         << ",\"area\":\"" << jsonEscape(detection.area) << "\"";

    if (!detection.species.empty()) {
        json << ",\"species\":\"" << jsonEscape(detection.species)
             << "\",\"species_confidence\":"
             << std::fixed << std::setprecision(3)
             << detection.speciesConfidence;
    }

    json << "}";

    const std::string details = json.str();

    rc = mosquitto_publish(
        client_,
        nullptr,
        detailsTopic().c_str(),
        static_cast<int>(details.size()),
        details.c_str(),
        0,
        false
    );

    if (rc != MOSQ_ERR_SUCCESS) {
        std::cerr << "MQTT details publish failed: "
                  << mosquitto_strerror(rc) << "\n";
    }
}
