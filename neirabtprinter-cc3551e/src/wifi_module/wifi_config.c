/**
 * @file    wifi_config.c
 * @brief   Wi-Fi station (STA) mode initialization.
 */

#include <string.h>

#include <FreeRTOS.h>
#include <task.h>

#include <wlan_if.h>
#include "uart_term.h"
#include "tcpip_if.h"

#include "wifi_config.h"

/* Event-group style notification bits for the Wi-Fi task */
#define WIFI_NOTIFY_CONNECTED       (1UL << 0)
#define WIFI_NOTIFY_DISCONNECTED    (1UL << 1)

static TaskHandle_t  wifiTaskHandle = NULL;
static volatile bool wifiStarted    = false;
static volatile bool wifiConnected  = false;
static volatile bool wifiHasIp      = false;
static void         *staNetif       = NULL;

/**
 * @brief   Pass a packet received by the Wi-Fi driver to lwIP.
 * @param   role   Wi-Fi role the packet was received on.
 * @param   inBuf  Ethernet frame.
 * @param   inLen  Frame length in bytes.
 */
static void Wifi_Receive(WlanRole_e role, uint8_t *inBuf, uint32_t inLen)
{
    if ((role == WLAN_ROLE_STA) && (staNetif != NULL))
    {
        TCPIP_IF_receive(staNetif, inBuf, inLen);
    }
}

/**
 * @brief   Send a packet from lwIP through the Wi-Fi driver.
 * @param   hNetif      lwIP network interface (unused).
 * @param   pPayload    Ethernet frame.
 * @param   payloadLen  Frame length in bytes.
 * @param   flags       Driver send flags.
 * @return  Always OSI_OK; a failed send is treated like a lost packet.
 */
static int Wifi_Send(void *hNetif, uint8_t *pPayload, int16_t payloadLen, uint32_t flags)
{
    (void)hNetif;
    Wlan_EtherPacketSend(WLAN_ROLE_STA, pPayload, payloadLen, (int16_t)flags);
    return OSI_OK;
}

/**
 * @brief   Handle IP status events reported by lwIP.
 * @param   pNetif   lwIP network interface (unused).
 * @param   status   IP acquired or lost.
 * @param   pParams  Unused.
 */
static void Wifi_TcpipEventHandler(void *pNetif, TcpipStatue_e status, void *pParams)
{
    (void)pNetif;
    (void)pParams;

    if (status == E_TCPIP_STATUS_IP_ACQUIRED)
    {
        wifiHasIp = true;
        Report("[WIFI] IP address acquired\r\n");
    }
    else if (status == E_TCPIP_STATUS_IP_LOST)
    {
        wifiHasIp = false;
        Report("[WIFI] IP address lost\r\n");
    }
}

/**
 * @brief   Handle WLAN events reported by the Wi-Fi host driver.
 * @param   pWlanEvent  Pointer to the WLAN event data.
 */
static void Wifi_EventHandler(WlanEvent_t *pWlanEvent)
{
    if (pWlanEvent == NULL)
    {
        return;
    }

    switch (pWlanEvent->Id)
    {
        case WLAN_EVENT_CONNECT:
            wifiConnected = true;
            Report("[WIFI] Connected to %s\r\n", WIFI_AP_SSID);
            TCPIP_IF_notifyLinkChange(staNetif, E_TCPIP_LINK_UP);
            Wlan_EtherPacketRecvRegisterCallback(WLAN_ROLE_STA, Wifi_Receive);
            if (wifiTaskHandle != NULL)
            {
                xTaskNotify(wifiTaskHandle, WIFI_NOTIFY_CONNECTED, eSetBits);
            }
            break;

        case WLAN_EVENT_DISCONNECT:
            wifiConnected = false;
            wifiHasIp     = false;
            Report("[WIFI] Disconnected (reason %d)\r\n",
                   pWlanEvent->Data.Disconnect.ReasonCode);
            TCPIP_IF_notifyLinkChange(staNetif, E_TCPIP_LINK_DOWN);
            Wlan_EtherPacketRecvRegisterCallback(WLAN_ROLE_STA, NULL);
            if (wifiTaskHandle != NULL)
            {
                xTaskNotify(wifiTaskHandle, WIFI_NOTIFY_DISCONNECTED, eSetBits);
            }
            break;

        default:
            break;
    }
}

/**
 * @brief   Request a connection to the configured access point.
 * @return  0 if the request was accepted, a negative error code otherwise.
 */
static int Wifi_Connect(void)
{
#if (WIFI_AP_SEC_TYPE == WLAN_SEC_TYPE_OPEN)
    return Wlan_Connect((const signed char *)WIFI_AP_SSID, strlen(WIFI_AP_SSID),
                        NULL, WLAN_SEC_TYPE_OPEN, NULL, 0, 0);
#else
    return Wlan_Connect((const signed char *)WIFI_AP_SSID, strlen(WIFI_AP_SSID),
                        NULL, WIFI_AP_SEC_TYPE,
                        WIFI_AP_PASSWORD, strlen(WIFI_AP_PASSWORD), 0);
#endif
}

/**
 * @brief   Start Wi-Fi, bring up the STA role and keep it connected.
 * @param   arg  Unused.
 */
static void Wifi_Task(void *arg)
{
    RoleUpStaCmd_t   staParams;
    WlanMacAddress_t macAddress;
    uint32_t notifyBits;
    int rc;

    (void)arg;

    /* Open the UART terminal used by Report() and by the Wi-Fi stack's logs */
    InitTerm();

    /* 1. Start the Wi-Fi stack and register the event handler */
    rc = Wlan_Start(Wifi_EventHandler);
    if (rc < 0)
    {
        Report("[WIFI] Wlan_Start failed: %d\r\n", rc);
        vTaskDelete(NULL);
        return;
    }
    wifiStarted = true;

    /* 2. Start lwIP and add the station network interface with DHCP */
    rc = TCPIP_IF_init(Wifi_TcpipEventHandler, true);
    if (rc != OSI_OK)
    {
        Report("[WIFI] TCPIP_IF_init failed: %d\r\n", rc);
        vTaskDelete(NULL);
        return;
    }

    macAddress.roleType = WLAN_ROLE_STA;
    Wlan_Get(WLAN_GET_MACADDRESS, &macAddress);
    staNetif = TCPIP_IF_addInterface("st", macAddress.pMacAddress, Wifi_Send,
                                     TCPIP_IF_FLAGS_DHCPC | TCPIP_IF_FLAGS_DEFAULT);
    if (staNetif == NULL)
    {
        Report("[WIFI] TCPIP_IF_addInterface failed\r\n");
        vTaskDelete(NULL);
        return;
    }
    TCPIP_IF_setInterfaceState(staNetif, E_TCPIP_IF_UP);

    /* 3. Bring up the station role */
    memset(&staParams, 0, sizeof(staParams));
    strncpy((char *)staParams.countryDomain, WIFI_COUNTRY_DOMAIN,
            sizeof(staParams.countryDomain));

    rc = Wlan_RoleUp(WLAN_ROLE_STA, &staParams, WLAN_WAIT_FOREVER);
    if (rc < 0)
    {
        Report("[WIFI] Wlan_RoleUp failed: %d\r\n", rc);
        vTaskDelete(NULL);
        return;
    }

    /* 4. Connect, and reconnect whenever the link drops */
    for (;;)
    {
        if (!wifiConnected)
        {
            Report("[WIFI] Connecting to %s...\r\n", WIFI_AP_SSID);
            rc = Wifi_Connect();
            if (rc < 0)
            {
                Report("[WIFI] Wlan_Connect failed: %d\r\n", rc);
                vTaskDelay(pdMS_TO_TICKS(WIFI_RECONNECT_DELAY_MS));
                continue;
            }
        }

        /* Wait for a connect/disconnect event */
        notifyBits = 0;
        xTaskNotifyWait(0, UINT32_MAX, &notifyBits, portMAX_DELAY);

        if (notifyBits & WIFI_NOTIFY_DISCONNECTED)
        {
            vTaskDelay(pdMS_TO_TICKS(WIFI_RECONNECT_DELAY_MS));
        }
    }
}

/**
 * @brief   Initialize Wi-Fi in station mode.
 * @return  0 on success, -1 if the task could not be created.
 */
int32_t Wifi_Init(void)
{
    BaseType_t ret;

    ret = xTaskCreate(Wifi_Task, "wifi",
                      WIFI_TASK_STACK_SIZE / sizeof(StackType_t),
                      NULL, WIFI_TASK_PRIORITY, &wifiTaskHandle);

    return (ret == pdPASS) ? 0 : -1;
}

/**
 * @brief   Get the Wi-Fi stack state.
 * @return  true once Wlan_Start() has succeeded, false otherwise.
 */
bool Wifi_IsStarted(void)
{
    return wifiStarted;
}

/**
 * @brief   Get the connection state.
 * @return  true while connected to the access point, false otherwise.
 */
bool Wifi_IsConnected(void)
{
    return wifiConnected;
}

/**
 * @brief   Get the IP state.
 * @return  true while an IP address is assigned, false otherwise.
 */
bool Wifi_HasIp(void)
{
    return wifiHasIp;
}
