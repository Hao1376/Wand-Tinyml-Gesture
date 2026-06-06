#ifndef _OTA_APP_H_
#define _OTA_APP_H_

#include "boot_flash.h"
#include "comm.h"
#include "ota_transport.h"

extern void get_active_app_address(const boot_metadata_t *meta);
extern uint32_t Validate_metadata_crc(const boot_metadata_t *meta);
extern void Save_Metadata_To_Flash(void);
extern void Load_Metadata_To_RAM(void);
extern uint32_t Save_New_Metadata(const OTA_Command_t *cmd);
extern int32_t Calculate_App_CRC32(boot_metadata_t *meta);
extern uint8_t Select_struct_for_ota(void);
extern boot_metadata_t g_newOTA_meta;
extern boot_metadata_t g_current_meta;
#endif
