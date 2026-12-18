/**
 * @file    bluetooth_provisioning.c
 * @brief   Wi-Fi provisioning GATT service (same layout as TI's SimpleLink Connect demo).
 */

#include <string.h>
#include <stdbool.h>

#include <FreeRTOS.h>
#include <task.h>
#include <semphr.h>

#include "host/ble_hs.h"
#include <wlan_if.h>
#include "uart_term.h"

#include "wifi_module/wifi_config.h"
#include "bluetooth_provisioning.h"

typedef struct
{
    char ssid[BLE_PROV_SSID_MAX_LEN + 1];
    char password[BLE_PROV_PASSWORD_MAX_LEN + 1];
    uint8_t security;
    bool    ssidSet;
    bool    passwordSet;
    bool    securitySet;
} BleProv_Credentials_t;

static uint16_t ssidHandle;
static uint16_t passwordHandle;
static uint16_t statusHandle;
static uint16_t securityHandle;

static uint16_t provStatus = BLE_PROV_STATUS_IDLE;
static uint16_t provConnHandle = BLE_HS_CONN_HANDLE_NONE;

static BleProv_Credentials_t credentials;
static SemaphoreHandle_t     credentialsMutex = NULL;
static SemaphoreHandle_t     connectSem       = NULL;

/**
 * @brief   Access callback for the write-only characteristics (SSID, password, security).
 * @param   connHandle  Connection handle.
 * @param   attrHandle  Attribute handle.
 * @param   ctxt        Access context.
 * @param   arg         Unused.
 * @return  0 to accept the write, or an ATT error code.
 */
static int BleProv_AccessWrite(uint16_t connHandle, uint16_t attrHandle,
                               struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)connHandle;
    (void)arg;

    if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR)
    {
        return BLE_ATT_ERR_UNLIKELY;
    }

    if (attrHandle != ssidHandle && attrHandle != passwordHandle && attrHandle != securityHandle)
    {
        return BLE_ATT_ERR_INVALID_HANDLE;
    }

    uint16_t len = OS_MBUF_PKTLEN(ctxt->om);
    uint16_t copied = 0;

    if ((attrHandle == ssidHandle && (len < 1 || len > BLE_PROV_SSID_MAX_LEN)) ||
        (attrHandle == passwordHandle && (len > BLE_PROV_PASSWORD_MAX_LEN)) ||
        (attrHandle == securityHandle && (len != 1))
    )
    {
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    }

    xSemaphoreTake(credentialsMutex, portMAX_DELAY);

    if (attrHandle == ssidHandle)
    {
        /* A new SSID starts a new set: drop the previous password and security type */
        memset(&credentials, 0, sizeof(credentials));
        ble_hs_mbuf_to_flat(ctxt->om, credentials.ssid, sizeof(credentials.ssid) - 1, &copied);
        credentials.ssid[copied] = '\0';
        credentials.ssidSet = true;
    }
    else if (attrHandle == passwordHandle)
    {
        ble_hs_mbuf_to_flat(ctxt->om, credentials.password, sizeof(credentials.password) - 1, &copied);
        credentials.password[copied] = '\0';
        credentials.passwordSet = true;
    }
    else
    {
        uint8_t security = 0;

        ble_hs_mbuf_to_flat(ctxt->om, &security, sizeof(security), &copied);
        if (security != WLAN_SEC_TYPE_OPEN && security != WLAN_SEC_TYPE_WPA_WPA2 &&
            security != WLAN_SEC_TYPE_WPA3)
        {
            xSemaphoreGive(credentialsMutex);
            return BLE_ATT_ERR_VALUE_NOT_ALLOWED;
        }
        credentials.security = security;
        credentials.securitySet = true;
    }

    xSemaphoreGive(credentialsMutex);

    return 0;
}

/**
 * @brief   Access callback for the connection status characteristic.
 *          A read is the app's "connect" trigger, as in TI's demo.
 * @param   connHandle  Connection handle.
 * @param   attrHandle  Attribute handle.
 * @param   ctxt        Access context.
 * @param   arg         Unused.
 * @return  0 on success, or an ATT error code.
 */
static int BleProv_AccessStatus(uint16_t connHandle, uint16_t attrHandle,
                                struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)attrHandle;
    (void)arg;

    if (ctxt->op != BLE_GATT_ACCESS_OP_READ_CHR)
    {
        return BLE_ATT_ERR_UNLIKELY;
    }

    provConnHandle = connHandle;
    provStatus = BLE_PROV_STATUS_START;

    if (os_mbuf_append(ctxt->om, &provStatus, sizeof(provStatus)) != 0)
    {
        return BLE_ATT_ERR_INSUFFICIENT_RES;
    }

    xSemaphoreGive(connectSem);

    return 0;
}

static const struct ble_gatt_svc_def provServices[] =
{
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = BLE_UUID16_DECLARE(BLE_PROV_SVC_UUID16),
        .characteristics = (struct ble_gatt_chr_def[])
        {
            {
                .uuid       = BLE_UUID16_DECLARE(BLE_PROV_CHR_SSID_UUID16),
                .access_cb  = BleProv_AccessWrite,
                .val_handle = &ssidHandle,
                .flags      = BLE_GATT_CHR_F_WRITE,
            },
            {
                .uuid       = BLE_UUID16_DECLARE(BLE_PROV_CHR_PASSWORD_UUID16),
                .access_cb  = BleProv_AccessWrite,
                .val_handle = &passwordHandle,
                .flags      = BLE_GATT_CHR_F_WRITE,
            },
            {
                .uuid       = BLE_UUID16_DECLARE(BLE_PROV_CHR_STATUS_UUID16),
                .access_cb  = BleProv_AccessStatus,
                .val_handle = &statusHandle,
                .flags      = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY,
            },
            {
                .uuid       = BLE_UUID16_DECLARE(BLE_PROV_CHR_SECURITY_UUID16),
                .access_cb  = BleProv_AccessWrite,
                .val_handle = &securityHandle,
                .flags      = BLE_GATT_CHR_F_WRITE,
            },
            {
                0,
            },
        },
    },
    {
        0,
    },
};

/**
 * @brief   Set the connection status and notify it to the connected phone.
 * @param   status  BLE_PROV_STATUS_* value.
 */
static void BleProv_NotifyStatus(uint8_t status)
{
    struct os_mbuf *om;

    provStatus = status;

    if (provConnHandle == BLE_HS_CONN_HANDLE_NONE)
    {
        return;
    }

    om = ble_hs_mbuf_from_flat(&status, sizeof(status));
    if (om != NULL)
    {
        ble_gatts_notify_custom(provConnHandle, statusHandle, om);
    }
}

/**
 * @brief   Check a set of credentials before using it.
 * @param   cred  Credentials to check.
 * @return  true if the set is complete and valid, false otherwise.
 */
static bool BleProv_IsValid(const BleProv_Credentials_t *cred)
{
    size_t passwordLen = strlen(cred->password);

    if (!cred->ssidSet || !cred->securitySet)
    {
        return false;
    }

    if (cred->security == WLAN_SEC_TYPE_OPEN)
    {
        return true;
    }

    return cred->passwordSet &&
           (passwordLen >= BLE_PROV_PASSWORD_MIN_LEN) &&
           (passwordLen <= BLE_PROV_PASSWORD_MAX_LEN);
}

/**
 * @brief   Provisioning task that handle all provisioning logic
 * @param   arg  Unused.
 */
static void Ble_ProvTask(void* arg)
{
    BleProv_Credentials_t cred;
    TickType_t            start;

    (void)arg;

    for (;;)
    {
        /* Wait for the app's connect trigger */
        xSemaphoreTake(connectSem, portMAX_DELAY);

        /* Take the received set and clear it, so the next attempt needs a full new set */
        xSemaphoreTake(credentialsMutex, portMAX_DELAY);
        cred = credentials;
        memset(&credentials, 0, sizeof(credentials));
        xSemaphoreGive(credentialsMutex);

        if (!BleProv_IsValid(&cred))
        {
            Report("[PROV] Incomplete or invalid credentials\r\n");
            BleProv_NotifyStatus(BLE_PROV_STATUS_FAILURE);
            continue;
        }

        if (cred.security == WLAN_SEC_TYPE_OPEN)
        {
            cred.password[0] = '\0';
        }

        Report("[PROV] New credentials for %s\r\n", cred.ssid);
        BleProv_NotifyStatus(BLE_PROV_STATUS_START);

        if (Wifi_SetCredentials(cred.ssid, cred.password, cred.security) != 0)
        {
            BleProv_NotifyStatus(BLE_PROV_STATUS_FAILURE);
            continue;
        }

        /* Wait until the new link has an IP address, or give up */
        start = xTaskGetTickCount();
        while (!Wifi_HasIp() &&
               ((xTaskGetTickCount() - start) < pdMS_TO_TICKS(BLE_PROV_CONNECT_TIMEOUT_MS)))
        {
            vTaskDelay(pdMS_TO_TICKS(BLE_PROV_POLL_MS));
        }

        if (Wifi_HasIp())
        {
            Report("[PROV] Connected to %s\r\n", cred.ssid);
            BleProv_NotifyStatus(BLE_PROV_STATUS_SUCCESS);
        }
        else
        {
            Report("[PROV] Connection to %s timed out\r\n", cred.ssid);
            BleProv_NotifyStatus(BLE_PROV_STATUS_FAILURE);
        }

        memset(&cred, 0, sizeof(cred));
    }
}

/**
 * @brief   Register the provisioning service and start the provisioning task.
 * @return  0 on success, a NimBLE error code or -1 otherwise.
 */
int32_t BleProv_Init(void)
{
    int rc;

    credentialsMutex = xSemaphoreCreateMutex();
    connectSem       = xSemaphoreCreateBinary();
    if ((credentialsMutex == NULL) || (connectSem == NULL))
    {
        return -1;
    }

    rc = ble_gatts_count_cfg(provServices);
    if (rc != 0)
    {
        return rc;
    }

    rc = ble_gatts_add_svcs(provServices);
    if (rc != 0)
    {
        return rc;
    }

    if (xTaskCreate(Ble_ProvTask, "ble_prov", BLE_PROV_TASK_STACK_SIZE / sizeof(StackType_t),
                    NULL, BLE_PROV_TASK_PRIORITY, NULL) != pdPASS)
    {
        return -1;
    }

    return 0;
}
