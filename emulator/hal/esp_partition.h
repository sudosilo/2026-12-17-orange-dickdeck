#pragma once
#include <Arduino.h>
typedef enum { ESP_PARTITION_TYPE_APP = 0, ESP_PARTITION_TYPE_DATA = 1 } esp_partition_type_t;
typedef enum { ESP_PARTITION_SUBTYPE_APP_FACTORY = 0, ESP_PARTITION_SUBTYPE_APP_OTA_0 = 0x10, ESP_PARTITION_SUBTYPE_ANY = 0xff } esp_partition_subtype_t;
struct esp_partition_t { esp_partition_type_t type; esp_partition_subtype_t subtype; uint32_t address, size; char label[17]; };
const esp_partition_t *esp_partition_find_first(esp_partition_type_t, esp_partition_subtype_t, const char *);
inline esp_err_t esp_partition_read(const esp_partition_t *p, size_t at, void *d, size_t n) { if (at + n > p->size) return ESP_FAIL; hal_flash_read(p->address + at, d, n); return ESP_OK; }
inline esp_err_t esp_partition_write(const esp_partition_t *p, size_t at, const void *d, size_t n) { if (at + n > p->size) return ESP_FAIL; hal_flash_write(p->address + at, d, n); return ESP_OK; }
inline esp_err_t esp_partition_erase_range(const esp_partition_t *p, size_t at, size_t n) { if (at + n > p->size) return ESP_FAIL; hal_flash_erase(p->address + at, n); return ESP_OK; }
