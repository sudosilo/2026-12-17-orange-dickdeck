#pragma once
#include <esp_partition.h>
#define ESP_IMAGE_HEADER_MAGIC 0xE9
#define ESP_APP_DESC_MAGIC_WORD 0xABCD5432
#define ESP_CHIP_ID_ESP32C6 0x000D
struct __attribute__((packed)) esp_image_header_t { uint8_t magic, segment_count, spi_mode, spi_speed; uint32_t entry_addr; uint8_t wp_pin, spi_pin_drv[3]; uint16_t chip_id; uint8_t min_chip_rev; uint16_t min_full, max_full; uint8_t reserved[4], hash_appended; };
struct esp_image_segment_header_t { uint32_t load_addr, data_len; };
// the page writes the image's length in reserv1[0]
struct esp_app_desc_t { uint32_t magic_word, secure_version, reserv1[2]; char version[32], project_name[32], time[16], date[16], idf_ver[32]; uint8_t app_elf_sha256[32]; uint32_t reserv2[20]; };
struct esp_partition_pos_t { uint32_t offset, size; };
struct esp_image_metadata_t { uint32_t image_len; };
static_assert(sizeof(esp_image_header_t) == 24 && sizeof(esp_app_desc_t) == 256, "image layout");
esp_err_t esp_image_get_metadata(const esp_partition_pos_t *, esp_image_metadata_t *);
