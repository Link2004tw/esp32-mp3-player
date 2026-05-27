#pragma once
#include "NetworkClient.h"

// SD/Bluetooth-only build: secure streams unused; alias to WiFiClient for linking.
using NetworkClientSecure = WiFiClient;
