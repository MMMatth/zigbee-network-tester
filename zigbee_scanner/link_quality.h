#ifndef ZIGBEE_SCANNER_LINK_QUALITY_H
#define ZIGBEE_SCANNER_LINK_QUALITY_H

#include "Zigbee.h"
#include "zdo/esp_zigbee_zdo_command.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

struct ParentLinkInfo {
    bool valid;
    uint16_t shortAddr;
    esp_zb_ieee_addr_t ieeeAddr;
    uint8_t lqi;
    int8_t rssi;
    uint8_t depth;
};

// Reads the parent info from the local neighbor table (instant, no radio traffic)
bool getParentLinkInfo(ParentLinkInfo &info) {
    info.valid = false;
    if (!esp_zb_lock_acquire(pdMS_TO_TICKS(1000))) {
        return false;
    }

    esp_zb_nwk_info_iterator_t it = ESP_ZB_NWK_INFO_ITERATOR_INIT;
    esp_zb_nwk_neighbor_info_t neighbor;
    esp_zb_nwk_neighbor_info_t bestCandidate;
    bool foundParent = false;
    bool foundSibling = false;

    while (esp_zb_nwk_get_next_neighbor(&it, &neighbor) == ESP_OK) {
        if (neighbor.relationship == ESP_ZB_NWK_RELATIONSHIP_PARENT) {
            bestCandidate = neighbor;
            foundParent = true;
            break;
        }
        if (neighbor.relationship == ESP_ZB_NWK_RELATIONSHIP_SIBLING) {
            if (!foundSibling) {
                bestCandidate = neighbor;
                foundSibling = true;
            } else if (neighbor.rssi > bestCandidate.rssi) {
                bestCandidate = neighbor;
            }
        }
    }

    if (foundParent || foundSibling) {
        info.valid = true;
        info.shortAddr = bestCandidate.short_addr;
        memcpy(info.ieeeAddr, bestCandidate.ieee_addr, sizeof(esp_zb_ieee_addr_t));
        info.lqi = bestCandidate.lqi;
        info.rssi = bestCandidate.rssi;
        info.depth = bestCandidate.depth;
    }

    esp_zb_lock_release();
    return info.valid;
}

int rssiLevel(int8_t rssi) {
    if (rssi >= -60) return 4;
    if (rssi >= -70) return 3;
    if (rssi >= -80) return 2;
    if (rssi >= -90) return 1;
    return 0;
}

String rssiBar(int8_t rssi) {
    switch (rssiLevel(rssi)) {
        case 0: return "[----]";
        case 1: return "[*---]";
        case 2: return "[**--]";
        case 3: return "[***-]";
        default: return "[****]";
    }
}

const char *formatIEEEAddressHex(const esp_zb_ieee_addr_t addr) {
    static char buf[20];
    snprintf(buf, sizeof(buf), "0x%02x%02x%02x%02x%02x%02x%02x%02x", 
             addr[7], addr[6], addr[5], addr[4], addr[3], addr[2], addr[1], addr[0]);
    return buf;
}

const char *rssiQualityLabel(int8_t rssi) {
    switch (rssiLevel(rssi)) {
        case 4: return "Excellent";
        case 3: return "Good";
        case 2: return "Fair";
        case 1: return "Poor";
        default: return "Very poor";
    }
}

namespace LinkQualityInternal {
static SemaphoreHandle_t mgmtLqiSemaphore() {
    static SemaphoreHandle_t sem = xSemaphoreCreateBinary();
    return sem;
}

static uint16_t targetShortAddr;
static bool resultValid;
static uint8_t resultLqi;
static uint16_t totalEntries;
static uint8_t receivedCount;

static void mgmtLqiRspHandler(const esp_zb_zdo_mgmt_lqi_rsp_t *rsp, void *user_ctx) {
    resultValid = false;
    totalEntries = 0;
    receivedCount = 0;

    if (rsp != nullptr && rsp->status == ESP_ZB_ZDP_STATUS_SUCCESS) {
        totalEntries = rsp->neighbor_table_entries;
        receivedCount = rsp->neighbor_table_list_count;
        for (uint8_t i = 0; i < rsp->neighbor_table_list_count; i++) {
            if (rsp->neighbor_table_list[i].network_addr == targetShortAddr) {
                resultValid = true;
                resultLqi = rsp->neighbor_table_list[i].lqi;
                break;
            }
        }
    }
    xSemaphoreGive(LinkQualityInternal::mgmtLqiSemaphore());
}
}  // namespace LinkQualityInternal

// Asks the parent for the LQI it measures on our uplink (Z2M-style, paginated Mgmt_Lqi_req)
bool getParentReportedLqi(uint16_t parentShortAddr, uint8_t &outLqi) {
    const uint16_t myAddr = esp_zb_get_short_address();
    uint16_t startIndex = 0;
    const uint8_t maxPages = 5;

    for (uint8_t page = 0; page < maxPages; page++) {
        LinkQualityInternal::targetShortAddr = myAddr;

        esp_zb_zdo_mgmt_lqi_req_param_t req;
        req.start_index = (uint8_t)startIndex;
        req.dst_addr = parentShortAddr;

        if (!esp_zb_lock_acquire(pdMS_TO_TICKS(1000))) {
            return false;
        }
        esp_zb_zdo_mgmt_lqi_req(&req, LinkQualityInternal::mgmtLqiRspHandler, nullptr);
        esp_zb_lock_release();

        if (xSemaphoreTake(LinkQualityInternal::mgmtLqiSemaphore(), pdMS_TO_TICKS(3000)) != pdTRUE) {
            return false;
        }

        if (LinkQualityInternal::resultValid) {
            outLqi = LinkQualityInternal::resultLqi;
            return true;
        }

        uint16_t nextIndex = startIndex + LinkQualityInternal::receivedCount;
        if (LinkQualityInternal::receivedCount == 0 || nextIndex >= LinkQualityInternal::totalEntries) {
            break;
        }
        startIndex = nextIndex;
    }
    return false;
}

// Makes the device leave its current parent and rejoin through the best router in range
bool forceParentRejoin() {
    if (!esp_zb_lock_acquire(pdMS_TO_TICKS(1000))) {
        return false;
    }
    esp_zb_zdo_mgmt_leave_req_param_t req;
    memset(&req, 0, sizeof(req));
    memset(req.device_address, 0, sizeof(esp_zb_ieee_addr_t));
    req.dst_nwk_addr = esp_zb_get_short_address();
    req.rejoin = 1;
    req.remove_children = 0;
    esp_zb_zdo_device_leave_req(&req, nullptr, nullptr);
    esp_zb_lock_release();
    return true;
}

#endif // ZIGBEE_SCANNER_LINK_QUALITY_H
