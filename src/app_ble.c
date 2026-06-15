#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/settings/settings.h>

#include "main.h"

LOG_MODULE_REGISTER(app_ble, LOG_LEVEL_INF);

static struct bt_gatt_discover_params discover_params;
static struct bt_gatt_read_params read_params;

static struct bt_conn *conn_connected;
static uint8_t discover_phase = 0;

uint16_t led_gatt_handle = 0;
uint16_t button_gatt_handle = 0;

static uint8_t gatt_read_func(struct bt_conn *conn, uint8_t err,
		    struct bt_gatt_read_params *params, const void *data,
		    uint16_t len)
{
	if (!data) {
		LOG_INF("No data received");
		return BT_GATT_ITER_STOP;
	}

	uint8_t* read_data = (uint8_t*)data;

	if (params->single.handle == led_gatt_handle) {
		LOG_INF("led %02x", read_data[0]);
	} else if (params->single.handle == button_gatt_handle) {
		LOG_INF("button %02x", read_data[0]);
	}

 	// printk("gatt_read: \r\n: ");
 	// for(int i=0; i<len; i++)
 	// {
 	// 	printk("%02x", read_data[i]);
 	// }
	// printk("\r\n");

	return BT_GATT_ITER_STOP;
}

static uint8_t discover_func(struct bt_conn *conn, const struct bt_gatt_attr *attr, struct bt_gatt_discover_params *params)
{
	int ret;
	char uuid_str[16];

	if(attr) 
	{		
        LOG_INF("[ATTRIBUTE] handle %u", attr->handle);	
		LOG_INF("uuid type = %d, val=%x", attr->uuid->type, BT_UUID_16(attr->uuid)->val);	  
	}
	switch(discover_phase) 
	{
    case 0:
        if(attr) {
			// Getting here, attr->uuid will be BT_UUID_GATT_PRIMARY 
			struct bt_gatt_service_val *svc_attr = attr->user_data;
			memcpy(uuid_str, BT_UUID_128(svc_attr->uuid)->val, 16);
			LOG_INF("UID: %02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
													uuid_str[15],
													uuid_str[14],
													uuid_str[13],
													uuid_str[12],
													uuid_str[11],
													uuid_str[10],
													uuid_str[9],
													uuid_str[8],
													uuid_str[7],
													uuid_str[6],
													uuid_str[5],
													uuid_str[4],
													uuid_str[3],
													uuid_str[2],
													uuid_str[1],
													uuid_str[0]);
			LOG_INF("attr is a primary service.  UUID type is %d, val = %x", 
													svc_attr->uuid->type, 
													BT_UUID_16(svc_attr->uuid)->val);
			
        } else {
            // No more service UUIDs.  Look for Characteristics. 
            LOG_INF("No more services, looking for characteristics");
			discover_params.uuid = NULL;
            discover_params.type = BT_GATT_DISCOVER_CHARACTERISTIC;
            discover_params.start_handle = BT_ATT_FIRST_ATTRIBUTE_HANDLE;
			discover_params.end_handle = BT_ATT_LAST_ATTRIBUTE_HANDLE;
			discover_phase = 1;

            ret = bt_gatt_discover(conn, params);
            if (ret) {
                LOG_INF("Discover failed - svc (err %d)", ret);
            }
            return BT_GATT_ITER_STOP;
		}
		break;
	case 1:
        if(attr) 
		{
			// Getting here, attr->uuid will be BT_UUID_GATT_CHRC 
			struct bt_gatt_chrc *chrc_attr = attr->user_data;
			memcpy(uuid_str, BT_UUID_128(chrc_attr->uuid)->val, 16);
			LOG_INF("UID: %02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
													uuid_str[15],
													uuid_str[14],
													uuid_str[13],
													uuid_str[12],
													uuid_str[11],
													uuid_str[10],
													uuid_str[9],
													uuid_str[8],
													uuid_str[7],
													uuid_str[6],
													uuid_str[5],
													uuid_str[4],
													uuid_str[3],
													uuid_str[2],
													uuid_str[1],
													uuid_str[0]);
			LOG_INF("attr is a characteristic.  UUID type is %d, val = %x", 
													chrc_attr->uuid->type, 
													BT_UUID_16(chrc_attr->uuid)->val);	
        } else {
            // Ran out of characteristics, look for CCCDs 
            LOG_INF("No more characteristics, looking for CCCDs");
			discover_params.uuid = NULL;
            discover_params.type = BT_GATT_DISCOVER_DESCRIPTOR;        		
            discover_params.start_handle = BT_ATT_FIRST_ATTRIBUTE_HANDLE;
			discover_params.end_handle = BT_ATT_LAST_ATTRIBUTE_HANDLE;
			discover_phase = 2;

            ret = bt_gatt_discover(conn, params);
            if (ret) {
                LOG_INF("Discover failed - chrc (err %d)", ret);
            }
            return BT_GATT_ITER_STOP;
		}
		break;
	case 2:
        if(attr) {
			memcpy(uuid_str, BT_UUID_128(attr->uuid)->val, 16);
			LOG_INF("UID: %02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
													uuid_str[15],
													uuid_str[14],
													uuid_str[13],
													uuid_str[12],
													uuid_str[11],
													uuid_str[10],
													uuid_str[9],
													uuid_str[8],
													uuid_str[7],
													uuid_str[6],
													uuid_str[5],
													uuid_str[4],
													uuid_str[3],
													uuid_str[2],
													uuid_str[1],
													uuid_str[0]);
            LOG_INF("attr is a CCCD.  UUID type is %d, val = %x", 
													attr->uuid->type, 
													BT_UUID_16(attr->uuid)->val);
			if (uuid_str[12] == 0x24) {
				button_gatt_handle = attr->handle;
			} else if (uuid_str[12] == 0x25) {
				led_gatt_handle = attr->handle;
			}

            if(attr->user_data == NULL) {
                LOG_INF("user_data is NULL");
            } else {
                struct bt_gatt_ccc *dope = attr->user_data;		
                LOG_INF("user data is %x", dope->flags);
            }

			if(!bt_uuid_cmp(attr->uuid, BT_UUID_DECLARE_16(0xffe2))) {
                LOG_INF("Found 0xffe2 CCCD for Report characteristic");
                
            }

            
        } else {
            LOG_INF("Discovery complete");
			
            return BT_GATT_ITER_STOP;
        }
        break;    
	}

	return BT_GATT_ITER_CONTINUE;
}

static int ble_connect_peripheral(const bt_addr_le_t *addr) 
{
	int ret = 0;
	struct bt_conn *conn;

	ret = bt_conn_le_create(addr, BT_CONN_LE_CREATE_CONN, BT_LE_CONN_PARAM_DEFAULT, &conn);
	if (ret) {
	    LOG_ERR("Create conn failed (err %d)", ret);
	} else {
	    bt_conn_unref(conn);
	}

	return ret;
}

static bool bt_data_parse_cb(struct bt_data *data, void *user_data)
{
    char *manufacturer_data = user_data;
	switch (data->type) {
    // case BT_DATA_NAME_COMPLETE:
    //     if (memcmp(data->data, "CS-IWPT", data->data_len) == 0) {
    //         LOG_HEXDUMP_INF(data->data, data->data_len, "BT_DATA_NAME_COMPLETE");
    //     }
    //     return true;
    case BT_DATA_MANUFACTURER_DATA:
        memcpy(manufacturer_data, data->data, data->data_len);
        return false;
	default:
		return true;
	}
}

static void scan_cb(const bt_addr_le_t *addr, int8_t rssi, uint8_t adv_type,
		    struct net_buf_simple *buf)
{
    char manufacturer_data[64] = { 0 };

    bt_data_parse(buf, bt_data_parse_cb, manufacturer_data);

	if (addr->a.val[0] == 0x82 && addr->a.val[1] == 0x19 && addr->a.val[2] == 0x2F && 
		addr->a.val[3] == 0xD9 && addr->a.val[4] == 0xF8 && addr->a.val[5] == 0xEB) {
		printk("adv type %d", adv_type);
		printk("address: %02x:%02x:%02x:%02x:%02x:%02x\r\n",
   	                        addr->a.val[0], 
   	                        addr->a.val[1], 
   	                        addr->a.val[2],
   	                        addr->a.val[3], 
   	                        addr->a.val[4],
   	                        addr->a.val[5]);
		printk("rssi: %d\r\n", rssi);
		// printk("manufacturer_data: ");
		// for (int i=0; i<strlen(manufacturer_data); i++) {
		// 	printk("%02x", manufacturer_data[i]);
		// }
		// printk("\r\n");

		ble_scan_stop();
		if (ble_connect_peripheral(addr) != 0) {
			ble_scan_start();
		}	
	}

    net_buf_simple_reset(buf);
}

static void connected(struct bt_conn *conn, uint8_t conn_err)
{
	int ret;

    LOG_INF("connected");
	conn_connected = bt_conn_ref(conn);

	if (conn == conn_connected) {
		discover_params.uuid = NULL;
		discover_params.func = discover_func;
		discover_params.start_handle = BT_ATT_FIRST_ATTRIBUTE_HANDLE;
		discover_params.end_handle = BT_ATT_LAST_ATTRIBUTE_HANDLE;
		discover_params.type = BT_GATT_DISCOVER_PRIMARY;
		
		discover_phase = 0;

		ret = bt_gatt_discover(conn_connected, &discover_params);
		if (ret) {
			LOG_INF("Discover failed(err %d)", ret);
			return;
		}
	}
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
    LOG_INF("disconnected");

	conn_connected = NULL;
	bt_conn_unref(conn);

	ble_scan_start();
}

static struct bt_conn_cb conn_callbacks = {
	.connected = connected,
	.disconnected = disconnected,
};

static void bt_ready(int err)
{
	if (err) {
		LOG_ERR("Bluetooth init failed (err %d)", err);
		return;
	}

	settings_subsys_init();
    settings_load();

	LOG_INF("Bluetooth initialized");

	ble_scan_start();
}

int ble_gatt_read(uint16_t handle)
{
	int ret = 0;

	// LOG_INF("handle: %d", handle);

	read_params.func = gatt_read_func;
	read_params.handle_count = 1;
	read_params.single.handle = handle;
	read_params.single.offset = 0;

	ret = bt_gatt_read(conn_connected, &read_params);
	if (ret) {
		LOG_ERR("Characteristic read failed.");
	}

	return ret;
}

int ble_scan_stop(void)
{
    int ret = 0;

    ret = bt_le_scan_stop();
	if (ret) {
		LOG_ERR("bt le scan stop error: %d", ret);
		return ret;
	}

	LOG_INF("ble scan stop");

    return ret;
}

int ble_scan_start(void)
{
    int ret = 0;

    struct bt_le_scan_param scan_param = {
		.type       = BT_LE_SCAN_TYPE_PASSIVE,
		.options    = BT_LE_SCAN_OPT_FILTER_DUPLICATE,
		.interval   = 32,  // 32 * 0.625 = 20ms
		.window     = 32,  // 32 * 0.625 = 20ms
	};

    ret = bt_le_scan_start(&scan_param, scan_cb);
	if (ret) {
		LOG_ERR("bt le scan start error: %d", ret);
		return ret;
	}

	LOG_INF("ble scan start");

    return ret;
}

int ble_deinit(void)
{
	int ret = 0; 

    ret = bt_disable();
    if (ret < 0) {
		LOG_ERR("bt disable error: %d", ret);
		return ret;
	}

	LOG_INF("ble deinit");

    return ret;
}

int ble_init(void)
{
    int ret;

    ret = bt_enable(bt_ready);
	if (ret < 0) {
		LOG_ERR("bt enable error: %d\n", ret);
		return ret;
	}
	
	bt_conn_cb_register(&conn_callbacks);
	
    return ret;
}
