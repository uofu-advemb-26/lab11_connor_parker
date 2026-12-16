/**
 * Copyright (c) 2022 Raspberry Pi (Trading) Ltd.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <stdio.h>
#include "pico/stdlib.h"
#include "FreeRTOS.h"
#include "task.h"
#include "btstack.h"
#include "btstack_event.h"
#include "pico/cyw43_arch.h"
#include "picow_bt_example_common.h"
#include "temp_sense.h"

#ifndef RUN_FREERTOS_ON_CORE
#define RUN_FREERTOS_ON_CORE 0
#endif

#define TEST_TASK_PRIORITY				( tskIDLE_PRIORITY + 2UL )
#define BLINK_TASK_PRIORITY				( tskIDLE_PRIORITY + 1UL )

int btstack_main(int argc, const char * argv[]);
static btstack_packet_callback_registration_t hci_event_callback_registration;
static uint8_t num_devices_connected = 0;

static void packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size){
    UNUSED(size);
    UNUSED(channel);
    bd_addr_t local_addr;
    if (packet_type != HCI_EVENT_PACKET) return;
    switch(hci_event_packet_get_type(packet)){
        case BTSTACK_EVENT_STATE:
            if (btstack_event_state_get_state(packet) != HCI_STATE_WORKING) return;
            gap_local_bd_addr(local_addr);
            printf("BTstack up and running on %s.\n", bd_addr_to_str(local_addr));
            break;

        case HCI_EVENT_DISCONNECTION_COMPLETE:
            num_devices_connected--;
            printf("Device handle 0x%04x disconnected, reason 0x%02x: %u devices connected\n", 
                hci_event_disconnection_complete_get_connection_handle(packet), 
                hci_event_disconnection_complete_get_reason(packet),
                num_devices_connected
            );
            break;

        case HCI_EVENT_LE_META:
            if (hci_event_le_meta_get_subevent_code(packet) == HCI_SUBEVENT_LE_CONNECTION_COMPLETE) {
                num_devices_connected++;
                printf("Device handle 0x%04x connected with %dms latency: %u devices connected\n", 
                    hci_subevent_le_connection_complete_get_connection_handle(packet),
                    hci_subevent_le_connection_complete_get_conn_latency(packet),
                    num_devices_connected
                );
            }
            break;

        default:
            break;
    }
}

void main_task(__unused void *params)
{
    // initialize CYW43 driver architecture
    // (will enable BT if/because CYW43_ENABLE_BLUETOOTH == 1)
    if (cyw43_arch_init()) {
        printf("failed to initialise cyw43_arch\n");
    } else {
        // inform about BTstack state
        hci_event_callback_registration.callback = &packet_handler;
        hci_add_event_handler(&hci_event_callback_registration);
        btstack_main(0, NULL);
    }

    while(true) {
        vTaskDelay(1000);
    }
}

void temp_task(__unused void *params)
{
    temperature_setup();
    float temp_c = 0.0;

    while (true) {
        temp_c = temperature_poll();
        printf("System Temp: %4f Deg C\n", temp_c);
        vTaskDelay(1000);
    }
}

int main()
{
    stdio_init_all();
    TaskHandle_t task;
    TaskHandle_t temp_task_hdl;
    xTaskCreate(main_task, "TestMainThread", 1024, NULL, TEST_TASK_PRIORITY, &task);
    xTaskCreate(temp_task, "TemperatureThread", 1024, NULL, TEST_TASK_PRIORITY, &temp_task_hdl);
    vTaskStartScheduler();
    return 0;
}
