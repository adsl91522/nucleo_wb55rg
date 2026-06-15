#ifndef APP_BLE_H
#define APP_BLE_H

int ble_gatt_read(uint16_t handle);
int ble_scan_stop(void);
int ble_scan_start(void);
int ble_deinit(void);
int ble_init(void);

extern uint16_t led_gatt_handle;
extern uint16_t button_gatt_handle;

#endif