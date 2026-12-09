// Bluetooth LE initialization (NimBLE host on the CC35xx BLE controller)

#ifndef BLUETOOTH_CONFIG_H_
#define BLUETOOTH_CONFIG_H_

#include <stdint.h>
#include <stdbool.h>

#define BLE_DEVICE_NAME          "neira-printer"   // GAP device name, also advertised
#define BLE_ADV_INSTANCE         (0U)              // Advertising set used
#define BLE_ADV_INTERVAL_MS      (100U)            // Advertising interval in ms
#define BLE_SYNC_TIMEOUT_MS      (5000U)           // Max wait for host/controller sync
#define BLE_START_POLL_MS        (100U)            // Poll period while waiting for Wi-Fi start
#define BLE_TASK_PRIORITY        (6U)              // Init task priority
#define BLE_TASK_STACK_SIZE      (2048U)           // Init task stack size in bytes
#define BLE_HOST_TASK_PRIORITY   (8U)              // NimBLE host task priority
#define BLE_HOST_TASK_STACK_SIZE (4096U)           // NimBLE host task stack size in bytes

int32_t Ble_Init(void);      // Create the task that initializes BLE once the radio core is up
bool    Ble_IsReady(void);   // True once the host and controller are synced

#endif // BLUETOOTH_CONFIG_H_
