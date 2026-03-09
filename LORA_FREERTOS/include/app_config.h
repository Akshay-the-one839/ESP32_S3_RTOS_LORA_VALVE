/*
 * =============================================================================
 *  app_config.h  —  Central configuration for LoRa Gateway (ESP32-S3 Zero Mini)
 *
 *  ONE place to change:
 *    - Pin numbers
 *    - UART settings
 *    - Server host / NVS namespace
 *    - SoftAP credentials
 *    - FreeRTOS event bits
 *    - All shared data types (structs)
 *    - All extern global handles (queues, mutex, event group)
 * =============================================================================
 */

#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/event_groups.h"
#include "freertos/timers.h"
#include "driver/gpio.h"
#include "driver/uart.h"

/* =============================================================================
 *  PIN DEFINITIONS  — change only here if you rewire
 * =============================================================================*/
#define WIFI_CONFIG_SW      GPIO_NUM_7    /* Short press = portal, Long = erase */
#define AUX_PIN             GPIO_NUM_13   /* LoRa E32 AUX — FALLING = data ready */
#define LED_PIN             GPIO_NUM_21   /* Status LED (active HIGH)            */
#define SIG_PIN             GPIO_NUM_6    /* Signal / activity indicator         */
#define VOLT_PIN            GPIO_NUM_5    /* Voltage sense input                 */

/* =============================================================================
 *  UART — LoRa E32
 *  Default UART0 pins on ESP32-S3: GPIO43 = TX, GPIO44 = RX
 *  USB-CDC handles debug logs automatically on ESP32-S3.
 * =============================================================================*/
#define LORA_UART_PORT      UART_NUM_0
#define LORA_UART_BAUD      9600
#define LORA_UART_BUF_SIZE  1024

/* =============================================================================
 *  APPLICATION CONSTANTS
 * =============================================================================*/
#define RESET_TIME_SECONDS  21600UL           /* Auto-restart after 6 hours    */
#define SERVER_HOST         "http://qbitronics.com"
#define NVS_NAMESPACE       "my-app"

/* SoftAP config portal credentials */
#define SOFTAP_SSID         "SMART LORAWAN"
#define SOFTAP_PASS         "password"
#define SOFTAP_TIMEOUT_MS   (240 * 1000)      /* Portal open for 4 minutes     */

/* =============================================================================
 *  FREERTOS EVENT GROUP BITS
 * =============================================================================*/
#define WIFI_CONNECTED_BIT  BIT0
#define INTERNET_OK_BIT     BIT1

/* =============================================================================
 *  SHARED DATA TYPES — passed between tasks via queues
 * =============================================================================*/

/** Valve payload parsed from HTTP server for one slave node */
typedef struct {
    char  slread;       /* Slave label: 'A', 'B', or 'C'              */
    char  v[8][8];      /* Valve IDs   v1..v8                          */
    char  vs[8][8];     /* Valve states vs1..vs8                       */
    char  bwmin[8];     /* Bandwidth minutes                           */
    char  bwhr[8];      /* Bandwidth hours                             */
    char  bwsec[8];     /* Bandwidth seconds                           */
    char  TR[8];        /* TR field from server payload                */
} server_payload_t;

/** ACK data received from LoRa slave, sent to http_update task */
typedef struct {
    char  SID;          /* Slave ID: 'A', 'B', or 'C'                 */
    char  vack[8][4];   /* Per-valve ACK: "0" or "1"                   */
} ack_data_t;

/** Transmit job queued from server_poll task to lora_tx task */
typedef struct {
    char  slread;       /* 'A', 'B', or 'C'                            */
    char  tx_buf[256];  /* Fully formatted LoRa data string            */
    bool  changed;      /* true = new command, false = keepalive       */
} tx_job_t;

/** Per-slave previous-state cache for change detection */
typedef struct {
    char  vs[8][8];     /* Last sent valve states                      */
    char  bwmin[8];     /* Last sent bwmin                             */
    bool  initialised;  /* false on first boot — forces first TX       */
} slave_prev_t;

/* =============================================================================
 *  GLOBAL NVS CREDENTIAL STRINGS
 *  Defined in main.c, used by all modules.
 * =============================================================================*/
extern char g_deviceid[20];
extern char g_tokenid[20];
extern char g_slaveid1[20];
extern char g_slaveid2[20];
extern char g_slaveid3[20];

/* =============================================================================
 *  GLOBAL FREERTOS HANDLES
 *  Defined in main.c, used across all modules.
 * =============================================================================*/
extern SemaphoreHandle_t   lora_mutex;       /* UART exclusive access          */
extern QueueHandle_t       aux_event_queue;  /* ISR  → lora_rx_task            */
extern QueueHandle_t       update_queue;     /* lora_rx → http_update task     */
extern QueueHandle_t       poll_queue;       /* server_poll → lora_tx task     */
extern EventGroupHandle_t  wifi_event_group; /* WIFI_CONNECTED | INTERNET_OK   */

/* =============================================================================
 *  GLOBAL PREVIOUS-STATE CACHE  (index: 0=A, 1=B, 2=C)
 * =============================================================================*/
extern slave_prev_t g_prev[3];

/* HTTP compare round-robin counter */
extern int g_val;

#ifdef __cplusplus
}
#endif
#endif /* APP_CONFIG_H */
