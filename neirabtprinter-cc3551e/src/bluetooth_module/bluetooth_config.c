/**
 * @file    bluetooth_config.c
 * @brief   Bluetooth LE initialization (NimBLE host on the CC35xx BLE controller).
 */

#include <string.h>

#include <FreeRTOS.h>
#include <task.h>
#include <semphr.h>

#include "host/ble_hs.h"
#include "host/util/util.h"
#include "nimble/nimble_npl.h"
#include "nimble/nimble_port.h"
#include "nimble/transport_impl.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#include "ble_if.h"
#include "uart_term.h"

#include "wifi_module/wifi_config.h"
#include "bluetooth_config.h"
#include "bluetooth_provisioning.h"

void ble_store_config_init(void);

static struct ble_npl_task hostTask;
static SemaphoreHandle_t   syncSem      = NULL;
static volatile bool       bleReady     = false;
static uint8_t             ownAddrType  = BLE_OWN_ADDR_PUBLIC;

static int Ble_StartAdvertising(void);

/**
 * @brief   NimBLE callback: GAP events for the advertising set.
 * @param   event  GAP event.
 * @param   arg    Unused.
 * @return  Always 0.
 */
static int Ble_GapEvent(struct ble_gap_event *event, void *arg)
{
    (void)arg;

    switch (event->type)
    {
        case BLE_GAP_EVENT_CONNECT:
            if (event->connect.status == 0)
            {
                Report("[BLE] Connected\r\n");
            }
            else
            {
                Report("[BLE] Connection failed: %d\r\n", event->connect.status);
                Ble_StartAdvertising();
            }
            break;

        case BLE_GAP_EVENT_DISCONNECT:
            Report("[BLE] Disconnected, reason %d\r\n", event->disconnect.reason);
            Ble_StartAdvertising();
            break;

        case BLE_GAP_EVENT_ADV_COMPLETE:
            if (event->adv_complete.reason != 0)
            {
                Ble_StartAdvertising();
            }
            break;

        default:
            break;
    }

    return 0;
}

/**
 * @brief   Configure and start connectable advertising with the device name.
 * @return  0 on success, a NimBLE error code otherwise.
 */
static int Ble_StartAdvertising(void)
{
    struct ble_gap_ext_adv_params params;
    struct ble_hs_adv_fields      fields;
    struct os_mbuf               *advData;
    ble_addr_t                    addr;
    int                           rc;

    memset(&params, 0, sizeof(params));
    params.legacy_pdu    = 1;
    params.connectable   = 1;
    params.scannable     = 1;
    params.itvl_min      = BLE_GAP_ADV_ITVL_MS(BLE_ADV_INTERVAL_MS);
    params.itvl_max      = BLE_GAP_ADV_ITVL_MS(BLE_ADV_INTERVAL_MS);
    params.channel_map   = 0x07;
    params.own_addr_type = ownAddrType;
    params.primary_phy   = BLE_HCI_LE_PHY_1M;
    params.secondary_phy = BLE_HCI_LE_PHY_1M;
    params.tx_power      = 127;
    params.sid           = 0;

    rc = ble_gap_ext_adv_remove(BLE_ADV_INSTANCE);
    if ((rc != 0) && (rc != BLE_HS_EALREADY))
    {
        return rc;
    }

    rc = ble_gap_ext_adv_configure(BLE_ADV_INSTANCE, &params, NULL, Ble_GapEvent, NULL);
    if (rc != 0)
    {
        return rc;
    }

    if (ownAddrType != BLE_OWN_ADDR_PUBLIC)
    {
        addr.type = BLE_ADDR_RANDOM;
        rc = ble_hs_id_copy_addr(addr.type, addr.val, NULL);
        if (rc == 0)
        {
            rc = ble_gap_ext_adv_set_addr(BLE_ADV_INSTANCE, &addr);
        }
        if (rc != 0)
        {
            return rc;
        }
    }

    memset(&fields, 0, sizeof(fields));
    fields.flags            = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.name             = (uint8_t *)BLE_DEVICE_NAME;
    fields.name_len         = (uint8_t)strlen(BLE_DEVICE_NAME);
    fields.name_is_complete = 1;

    advData = os_msys_get_pkthdr(BLE_HCI_MAX_ADV_DATA_LEN, 0);
    if (advData == NULL)
    {
        return BLE_HS_ENOMEM;
    }

    rc = ble_hs_adv_set_fields_mbuf(&fields, advData);
    if (rc != 0)
    {
        os_mbuf_free_chain(advData);
        return rc;
    }

    rc = ble_gap_ext_adv_set_data(BLE_ADV_INSTANCE, advData);
    if (rc != 0)
    {
        return rc;
    }

    return ble_gap_ext_adv_start(BLE_ADV_INSTANCE, 0, 0);
}

/**
 * @brief   NimBLE callback: host and controller are synced.
 */
static void Ble_OnSync(void)
{
    ble_hs_util_ensure_addr(0);
    ble_hs_id_infer_auto(0, &ownAddrType);

    bleReady = true;
    xSemaphoreGive(syncSem);
}

/**
 * @brief   NimBLE callback: the host was reset.
 * @param   reason  Reset reason code.
 */
static void Ble_OnReset(int reason)
{
    bleReady = false;
    Report("[BLE] Host reset, reason %d\r\n", reason);
}

/**
 * @brief   NimBLE host task: run the host event loop.
 * @param   arg  Unused.
 */
static void Ble_HostTask(void *arg)
{
    (void)arg;
    nimble_port_run();
}

/**
 * @brief   Enable the BLE controller and start the NimBLE host.
 * @return  0 on success, a negative value on failure.
 */
static int32_t Ble_Start(void)
{
    int rc;

    BleIf_OpenTransport();

    rc = BleIf_EnableBLE();
    if (rc != 0)
    {
        Report("[BLE] BleIf_EnableBLE failed: %d\r\n", rc);
        return -2;
    }

    nimble_port_init();
    ble_transport_ll_init();

    ble_hs_cfg.sync_cb  = Ble_OnSync;
    ble_hs_cfg.reset_cb = Ble_OnReset;

    ble_svc_gap_init();
    ble_svc_gatt_init();

    rc = BleProv_Init();
    if (rc != 0)
    {
        Report("[BLE] Provisioning service registration failed: %d\r\n", rc);
        return -6;
    }

    ble_svc_gap_device_name_set(BLE_DEVICE_NAME);
    ble_store_config_init();

    rc = ble_npl_task_init(&hostTask, "nimble_host", Ble_HostTask, NULL,
                           BLE_HOST_TASK_PRIORITY, BLE_NPL_TIME_FOREVER,
                           NULL, BLE_HOST_TASK_STACK_SIZE);
    if (rc != 0)
    {
        Report("[BLE] Host task creation failed: %d\r\n", rc);
        return -3;
    }

    if (xSemaphoreTake(syncSem, pdMS_TO_TICKS(BLE_SYNC_TIMEOUT_MS)) != pdTRUE)
    {
        Report("[BLE] Host/controller sync timed out\r\n");
        return -4;
    }

    rc = Ble_StartAdvertising();
    if (rc != 0)
    {
        Report("[BLE] Advertising failed: %d\r\n", rc);
        return -5;
    }

    Report("[BLE] Advertising as \"%s\"\r\n", BLE_DEVICE_NAME);
    return 0;
}

/**
 * @brief   Wait until the radio core is up, initialize BLE, then exit.
 * @param   arg  Unused.
 */
static void Ble_InitTask(void *arg)
{
    (void)arg;

    while (!Wifi_IsStarted())
    {
        vTaskDelay(pdMS_TO_TICKS(BLE_START_POLL_MS));
    }

    Ble_Start();
    vTaskDelete(NULL);
}

/**
 * @brief   Create the task that initializes BLE once the radio core is up.
 * @return  0 on success, -1 if the semaphore or task could not be created.
 */
int32_t Ble_Init(void)
{
    syncSem = xSemaphoreCreateBinary();
    if (syncSem == NULL)
    {
        return -1;
    }

    if (xTaskCreate(Ble_InitTask, "ble_init", BLE_TASK_STACK_SIZE / sizeof(StackType_t),
                    NULL, BLE_TASK_PRIORITY, NULL) != pdPASS)
    {
        return -1;
    }

    return 0;
}

/**
 * @brief   Get the BLE state.
 * @return  true once the host and controller are synced, false otherwise.
 */
bool Ble_IsReady(void)
{
    return bleReady;
}
