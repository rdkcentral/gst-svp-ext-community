// Implementation file: gst_rdk_parser_h264.cpp
#include "gst_rdk_parser_h264.h"

#include <string.h>

#include <vector>
#include <cstdio>

#include <gst/base/gstbytewriter.h>
#include <cstdint>
#include <cinttypes>


void parse_sps(const guint8 *data, gsize size, GstElement *element)
{
    if (size < 4)
    {
        GST_WARNING_OBJECT(element, "SPS size is too small");
        return;
    }

    guint profile_idc = data[1];
    guint constraint_set_flags = (data[2] & 0xFC) >> 2;
    guint level_idc = data[3];

    GST_WARNING_OBJECT(element, "SPS: profile_idc=%u, constraint_set_flags=%u, level_idc=%u",
                        profile_idc, constraint_set_flags, level_idc);

    guint offset = 4; // Start parsing after profile_idc, constraint flags, and level_idc
    guint seq_parameter_set_id = (data[offset] & 0x1F);
    offset++;

    GST_WARNING_OBJECT(element, "SPS: seq_parameter_set_id=%u", seq_parameter_set_id);

    guint log2_max_frame_num_minus4 = (data[offset] & 0xF0) >> 4;
    guint pic_order_cnt_type = (data[offset] & 0x0F);
    offset++;

    GST_WARNING_OBJECT(element, "SPS: log2_max_frame_num_minus4=%u, pic_order_cnt_type=%u",
                     log2_max_frame_num_minus4, pic_order_cnt_type);

    // Skipping parsing additional fields for simplicity; real implementation should follow H.264 spec

    guint pic_width_in_mbs_minus1 = (data[offset] & 0xFF);
    offset++;
    guint pic_height_in_map_units_minus1 = (data[offset] & 0xFF);
    offset++;

    gboolean frame_mbs_only_flag = (data[offset] & 0x80) >> 7;
    offset++;

    guint width = (pic_width_in_mbs_minus1 + 1) * 16;
    guint height = (pic_height_in_map_units_minus1 + 1) * 16 * (frame_mbs_only_flag ? 1 : 2);

    GST_WARNING_OBJECT(element, "SPS: width=%u, height=%u", width, height);
}

void parse_pps(const guint8 *data, gsize size, GstElement *element)
{
    if (size < 2)
    {
        GST_WARNING_OBJECT(element, "PPS size is too small");
        return;
    }

    guint pic_parameter_set_id = (data[1] & 0x1F);
    guint seq_parameter_set_id = (data[2] & 0x1F);
    guint entropy_coding_mode_flag = (data[3] & 0x80) >> 7;
    guint pic_init_qp_minus26 = data[4] - 26;
    guint deblocking_filter_control_present_flag = (data[5] & 0x10) >> 4;

    GST_WARNING_OBJECT(element, "PPS: pic_parameter_set_id=%u, seq_parameter_set_id=%u, entropy_coding_mode_flag=%u, pic_init_qp_minus26=%d, deblocking_filter_control_present_flag=%u",
                        pic_parameter_set_id, seq_parameter_set_id, entropy_coding_mode_flag, pic_init_qp_minus26, deblocking_filter_control_present_flag);

    // Add more field parsing as per the H.264 specification
}

gboolean gst_rdk_parse_avc_config_record(const guint8 *data, gsize size, avc_config_record* record)
{
    if (size < 6)
    {
        GST_ERROR("Invalid codec data size");
        return FALSE;
    }

    if (data[0] != 1)
    {
        GST_ERROR("Unsupported codec version");
        return FALSE;
    }

    // Find configurationVersion
    record->configurationVersion = data[0];
    // Find AVCProfileIndication
    record->AVCProfileIndication = data[1];
    // Find profile_compatibility
    record->profile_compatibility = data[2];
    // Find level_idc
    record->level_idc = data[3];
    // Find lengthSizeMinusOne
    record->lengthSizeMinusOne = data[4] & 0x03;
    // Find numOfSequenceParameterSets
    record->numOfSequenceParameterSets = data[5] & 0x1F;
    // Find numOfPictureParameterSets
    //record->numOfPictureParameterSets = data[6] & 0x1F;

    record->initialized = TRUE;

    return TRUE;
}

gboolean gst_rdk_create_sps_pps_buffer(GstElement *parser, avc_config_record* record, guint8* data, gsize size, GstBuffer** pp_sps_pps_buf)
{
    gboolean                retVal = FALSE;
    std::vector<GstBuffer*> nals;
    const gsize             start_code_length = 4;
    const guint8            start_code[] = {0x00, 0x00, 0x00, 0x01};
    size_t                  totalNalBlockSize = 0;

    guint8 num_sps = record->numOfSequenceParameterSets;
    guint32 sps_size = 0;
    guint8* ptr = data + 6; 
    for (int i = 0; i < num_sps; ++i) {
        sps_size = (ptr[0] << 8) | ptr[1];
        ptr += 2;
        guint8* sps = ptr;
        g_print("SPS #%d (size: %u): ", i + 1, sps_size);
        for (guint16 j = 0; j < sps_size; ++j)
            g_print("%02X ", ptr[j]);
        g_print("\n");

        GstBuffer *sps_buf = gst_buffer_new_allocate(NULL, sps_size + 4, NULL);
        totalNalBlockSize += sps_size + 4;
        GST_WARNING_OBJECT(parser, "SPS Total block size now %zu", totalNalBlockSize);

        GstMapInfo map_info;
        if (!gst_buffer_map(sps_buf, &map_info, GST_MAP_WRITE))
        {
            GST_ERROR_OBJECT(parser, "Failed to map nal buffer");
            return FALSE;
        }

        memcpy(map_info.data, start_code, start_code_length);
        gst_buffer_unmap(sps_buf, &map_info);

        parse_sps(sps, sps_size, GST_ELEMENT(parser));
        gst_buffer_fill(sps_buf, start_code_length, sps, sps_size);
        nals.push_back(sps_buf);

        ptr += sps_size;
    }

    guint8 num_pps = *(ptr++);
    guint32 pps_size = 0;
    for (int i = 0; i < num_pps; ++i) {
        pps_size = (ptr[0] << 8) | ptr[1];
        ptr += 2;
        guint8* pps = ptr;
        g_print("PPS #%d (size: %u): ", i + 1, pps_size);
        for (guint16 j = 0; j < pps_size; ++j)
            g_print("%02X ", ptr[j]);
        g_print("\n");

        parse_pps(pps, pps_size, GST_ELEMENT(parser));
        GstBuffer *pps_buf = gst_buffer_new_allocate(NULL, pps_size + 4, NULL);
        totalNalBlockSize += pps_size + 4;

        GST_WARNING_OBJECT(parser, "PPS Total block size now %zu", totalNalBlockSize);

        GstMapInfo map_info;
        if (!gst_buffer_map(pps_buf, &map_info, GST_MAP_WRITE))
        {
            GST_ERROR_OBJECT(parser, "Failed to map nal buffer");
            return FALSE;
        }

        memcpy(map_info.data, start_code, start_code_length);
        gst_buffer_unmap(pps_buf, &map_info);


        gst_buffer_fill(pps_buf, start_code_length, pps, pps_size);

        nals.push_back(pps_buf);

        ptr += pps_size;
    }

    if (sps_size > 0 || pps_size > 0) {
        GST_WARNING_OBJECT(parser, "Allocating codec data buffer for %zu", totalNalBlockSize);

        *pp_sps_pps_buf = gst_buffer_new_allocate(NULL, 0, NULL);

        const size_t numNals = nals.size();
        for (size_t i = 0; i < numNals; ++i)
        {
          GstBuffer* nal = nals[i];
          gst_buffer_append(*pp_sps_pps_buf, nal);

          gst_buffer_unref(nal);
        }

        nals.clear();

        retVal = TRUE;
    }

    return retVal;
}

gboolean gst_rdk_parser_change_header_to_start_code(guint8* ptr_nalu, guint8 header_size)
{
    gboolean retVal = FALSE;

    guint8 start_code4[] = {0x00, 0x00, 0x00, 0x01};
    guint8 start_code3[] = {0x00, 0x00, 0x01};

    // Convert the frame buffer from AVC NALUs to byte-stream format
    if(header_size == 4)
    {
        GST_DEBUG("Changing header to start code 4");
        memcpy(ptr_nalu, start_code4, sizeof(start_code4));
        retVal = TRUE;
    }
    else if(header_size == 3)
    {
        GST_DEBUG("Changing header to start code 3");
        memcpy(ptr_nalu, start_code3, sizeof(start_code3));
        retVal = TRUE;
    }
    else if(header_size == 2)
    {
        GST_ERROR("Unsupported header size: %u", header_size);
        // guint8 *buf_data    = buf_map.data;
        // gsize buf_size      = buf_map.size;
        // guint8 nal_4[4] = {0, 0, 0, 1};

        // // Allocate a new buffer to hold the 4 byte NAL and the original data
        // guint8 size_difference = sizeof(nal_4) - record->lengthSizeMinusOne + 1; // Account for the -1
        // guint8 *new_data = g_malloc0(buf_size + size_difference);
        // memcpy(new_data, nal_4, sizeof(nal_4));
        // memcpy(new_data + sizeof(nal_4), buf_data + size_difference, buf_size - size_difference);
        // // Create a new memory object with the new data
        // GstMemory* new_mem = gst_memory_new_wrapped(0, new_data, buf_size + size_difference, 0, buf_size + size_difference, NULL, NULL);
        // // Replace a new buffer with the new data 
        // gst_buffer_replace_all_memory(inbuf, new_mem);
    }
    else if(header_size == 1)
    {
        GST_ERROR("Unsupported header size: %u", header_size);
        // No start code needed for single byte length
    }
    else {
        GST_ERROR("Unsupported header size: %u", header_size);
    }

    return retVal;
}

gboolean gst_rdk_parse_convert_to_annex_b(GstElement *parser, avc_config_record* record, GstBuffer *inbuf)
{
    gboolean retVal = FALSE;

    // Read the size of the data from the buffer
    GstMapInfo map_info;
    gst_buffer_map(inbuf, &map_info, (GstMapFlags)(GST_MAP_READ | GST_MAP_WRITE));
    guint8* buf_data = map_info.data;
    gsize   buf_size = map_info.size;

    GST_DEBUG_OBJECT(parser, "Buffer size is %zu", buf_size);

    guint8 header_size = record->lengthSizeMinusOne + 1;
    guint32 data_size = 0;

    guint32 remaining_size = buf_size;
    guint8* ptr_nalu = buf_data;
    guint32 nal_count = 0;
    // Is there more than one NAL in the data
    while(remaining_size > 0)
    {
        GST_INFO_OBJECT(parser, "Remaining size is %u header size %u", remaining_size, header_size);

        // Read the size of the NAL unit
        memcpy(&data_size + (4 - header_size), ptr_nalu, header_size);

        // Print out the NAL data in hex format
        // for (gsize i = 0; i < header_size; i++)
        // {
        //     GST_ERROR_OBJECT(parser, "NAL header[%zu]=0x%02X", i, ((guint8*)&data_size)[i]);
        // }
        // Convert the size to host byte order
        data_size = GUINT32_FROM_BE(data_size);

        GST_INFO_OBJECT(parser, "NAL data size is %u header_size %u ptr %p", data_size, header_size, ptr_nalu);

        // Change header to the start code
        gst_rdk_parser_change_header_to_start_code(ptr_nalu, header_size);

        // step over the data
        remaining_size -= (header_size + data_size);
        GST_INFO_OBJECT(parser, "Remaining size is %u", remaining_size);
        ptr_nalu += (header_size + data_size);
        GST_INFO_OBJECT(parser, "ptr_nalu size is %p step %u", ptr_nalu, (header_size + data_size));
        nal_count++;
    }

    if(nal_count != 1) {
        GST_WARNING_OBJECT(parser, "NAL count is %u for frame of size %u", nal_count, buf_size);
    }

    gst_buffer_unmap(inbuf, &map_info);
    return retVal;
}

