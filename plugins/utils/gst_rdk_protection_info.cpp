// Implementation file: gst_rdk_parser_info.cpp
#include "gst_rdk_protection_info.h"

#include <string.h>

#include <vector>
#include <cstdio>

#include <gst/base/gstbytewriter.h>
#include <cstdint>
#include <cinttypes>

#define LOG_INFO(...)       GST_INFO(__VA_ARGS__)
#define LOG_WARNING(...)    GST_WARNING(__VA_ARGS__)
#define LOG_ERROR(...)      GST_ERROR(__VA_ARGS__)

void log_subsample_map(GstBuffer* subSampleMap, guint subSampleCount)
{
    GstMapInfo mapInfo;
    if (gst_buffer_map(subSampleMap, &mapInfo, GST_MAP_READ))
    {
        uint8_t *mappedSubSample        = reinterpret_cast<uint8_t* >(mapInfo.data);
        uint32_t mappedSubSampleSize    = static_cast<uint32_t >(mapInfo.size);

        LOG_INFO("mappedSubSampleSize: %u", mappedSubSampleSize);

        // For all the subsamples
        for(uint32_t i = 0; i < subSampleCount; i++)
        {
            uint16_t clearBytes = 0;
            uint32_t encryptedBytes = 0;

            // Read the clear bytes
            memcpy(&clearBytes, mappedSubSample, 2);
            clearBytes = GUINT16_FROM_BE(clearBytes);

            // Read the encrypted bytes
            memcpy(&encryptedBytes, mappedSubSample + 2, 4);
            encryptedBytes = GUINT32_FROM_BE(encryptedBytes);

            LOG_INFO("SubSample %d: Clear Bytes: %hu, Encrypted Bytes: %u", i, clearBytes, encryptedBytes);

            mappedSubSample += (2 + 4);
        }

        gst_buffer_unmap(subSampleMap, &mapInfo);
    }
    else
    {
        LOG_ERROR("Failed to map subsample buffer");
    }

    return;
}

void log_iv(GstBuffer* iv, guint ivSize)
{
    GstMapInfo mapInfo;
    if (gst_buffer_map(iv, &mapInfo, GST_MAP_READ))
    {
        uint8_t *mappedIV        = reinterpret_cast<uint8_t* >(mapInfo.data);
        uint32_t mappedIVSize    = static_cast<uint32_t >(mapInfo.size);

        LOG_INFO("mappedIVSize: %u (ivSize %u)", mappedIVSize, ivSize);

        gchar strIVData[256];
        gchar* ptr = strIVData;
        for(uint32_t i = 0; i < mappedIVSize; i++)
        {
            sprintf(ptr, "0x%02X ", mappedIV[i]);
            ptr += 5;
        }
        LOG_INFO("IV: %s", strIVData);

        gst_buffer_unmap(iv, &mapInfo);
    }
    else
    {
        LOG_ERROR("Failed to map IV");
    }

    return;
}

void release_protection_info(ProtectionInfo* info)
{
    LOG_INFO("Releasing protection info");
    // Not sure about cipherMode??

    if (info->iv) {
        gst_buffer_unref(info->iv);
        info->iv = NULL;
    }
    // if (info->keyId) {
    //     gst_buffer_unref(info->keyId);
    //     info->keyId = NULL;
    // }
    if (info->subSampleMap) {
        gst_buffer_unref(info->subSampleMap);
        info->subSampleMap = NULL;
    }

    // Set the values to 0
    info->ivSize = 0;
    info->subSampleCount = 0;
    info->cipherMode = NULL;
}

gboolean parse_protection_info(GstStructure* protectionInfo, ProtectionInfo* info)
{
    gboolean retVal = false;

    if (!protectionInfo || !info) {
        LOG_ERROR("Invalid arguments, protectionInfo: %p, info: %p", protectionInfo, info);
    }
    else {
        // Clear out the structure 
        release_protection_info(info);

        LOG_INFO("protection meta: %" GST_PTR_FORMAT, protectionInfo);

        // Get the cipher mode
        info->cipherMode = gst_structure_get_string(protectionInfo, "cipher-mode");
        if (info->cipherMode != NULL) {
            LOG_INFO("Cipher mode: %s", info->cipherMode);
        }
        else {
            LOG_ERROR("Failed to get cipher mode");
        }

        // Get the IV size
        info->ivSize = 0;
        if (gst_structure_get_uint(protectionInfo, "iv_size", &info->ivSize)) {
            LOG_INFO("IV size: %u", info->ivSize);
        }
        else {
            LOG_ERROR("Failed to get IV size");
        }
        if(info->ivSize != 0) {
            // Get the IV
            GValue* ivValue = gst_structure_get_value(protectionInfo, "iv");
            if (ivValue != NULL) {
                // Print the IV bytes in hex format
                info->iv = gst_buffer_copy_deep(gst_value_get_buffer(ivValue));
                log_iv(info->iv, info->ivSize);
            }
            else {
                LOG_ERROR("Failed to get IV");
            }
        }
        else {
            LOG_ERROR("IV size is 0");
        }

        // Get the subsample count
        info->subSampleCount = 0;
        if (!gst_structure_get_uint(protectionInfo, "subsample_count", &info->subSampleCount)) {
            LOG_ERROR("failed to get subsample_count");
        }
        LOG_INFO("got subsample count of %d", info->subSampleCount);

        if(info->subSampleCount != 0)
        {
            // Get the subsamples buffer
            GValue* value = gst_structure_get_value(protectionInfo, "subsamples");
            if (value != NULL)
            {
                info->subSampleMap = gst_buffer_copy_deep(gst_value_get_buffer(value));
                log_subsample_map(info->subSampleMap, info->subSampleCount);
            }
            else
            {
                LOG_ERROR("Failed to get subsamples");
            }
        }
        else 
        {
            LOG_ERROR("Subsample count is 0");
        }

        retVal = true;
    }

    return retVal;
}

gboolean get_subsample_info(ProtectionInfo* info, guint index, guint16* clearSize, guint32* encryptedSize)
{
    gboolean retVal = false;
    GstBuffer* subSampleMap = info->subSampleMap;

    if (!subSampleMap || !clearSize || !encryptedSize) {
        LOG_ERROR("Invalid arguments, subSampleMap: %p, clearSize: %p, encryptedSize: %p", subSampleMap, clearSize, encryptedSize);
    }
    else {
        GstMapInfo mapInfo;
        if (gst_buffer_map(subSampleMap, &mapInfo, GST_MAP_READ))
        {
            uint8_t *mappedSubSample        = reinterpret_cast<uint8_t* >(mapInfo.data);
            uint32_t mappedSubSampleSize    = static_cast<uint32_t >(mapInfo.size);

            LOG_INFO("mappedSubSampleSize: %u", mappedSubSampleSize);

            if(index >= (mappedSubSampleSize / (2 + 4)))
            {
                LOG_ERROR("Index %u is out of bounds for subsample map of size %u", index, mappedSubSampleSize);
            }
            else {
                uint16_t clearBytes = 0;
                uint32_t encryptedBytes = 0;

                // Find the subsample at the given index
                for(uint32_t i = 0; i <= index; i++)
                {
                    // Read the clear bytes
                    memcpy(&clearBytes, mappedSubSample, 2);
                    *clearSize = GUINT16_FROM_BE(clearBytes);

                    // Read the encrypted bytes
                    memcpy(&encryptedBytes, mappedSubSample + 2, 4);
                    *encryptedSize = GUINT32_FROM_BE(encryptedBytes);

                    LOG_INFO("SubSample %d: Clear Bytes: %hu, Encrypted Bytes: %u", i, *clearSize, *encryptedSize);

                    mappedSubSample += (2 + 4);
                }
            }

            gst_buffer_unmap(subSampleMap, &mapInfo);

            retVal = true;
        }
        else
        {
            LOG_ERROR("Failed to map subsample buffer");
        }
    }

    return retVal;
}

gboolean edit_subsample_map(ProtectionInfo* info, guint index, guint16 clearSize, guint32 encryptedSize)
{
    gboolean retVal = false;
    GstBuffer* subSampleMap = info->subSampleMap;

    if (!subSampleMap && index < info->subSampleCount) {
        LOG_ERROR("Invalid arguments, subSampleMap: %p index %u count %u", subSampleMap, index, info->subSampleCount);
    }
    else {
        GstMapInfo mapInfo;
        if (gst_buffer_map(subSampleMap, &mapInfo, GST_MAP_READWRITE))
        {
            uint8_t *mappedSubSample        = reinterpret_cast<uint8_t* >(mapInfo.data);
            uint32_t mappedSubSampleSize    = static_cast<uint32_t >(mapInfo.size);

            LOG_INFO("mappedSubSampleSize: %u index %u, clear %u encrypted %u", mappedSubSampleSize, index, clearSize, encryptedSize);

            // Move the the subsample at the given index
            mappedSubSample += (index * (2 + 4));

            // Write the new values
            guint16 clearBE = GUINT16_TO_BE(clearSize);
            guint32 encBE   = GUINT32_TO_BE(encryptedSize);
            memcpy(mappedSubSample, &clearBE, sizeof(guint16));
            memcpy(mappedSubSample + sizeof(guint16), &encBE, sizeof(guint32));

            gst_buffer_unmap(subSampleMap, &mapInfo);

            // Log the changes in the map
            log_subsample_map(subSampleMap, info->subSampleCount);

            retVal = true;
        }
        else
        {
            LOG_ERROR("Failed to map subsample buffer");
        }
    }

    return retVal;
}

