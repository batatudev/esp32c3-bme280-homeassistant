#pragma once
#include <Arduino.h>

void buildMqttTopics();
void pubAllDiscovery();
bool connectMqttOnce(uint32_t timeoutMs = 4000);
void publishStatesToMqtt();
void publishControlStates();