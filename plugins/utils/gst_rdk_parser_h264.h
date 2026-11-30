// Header file: gst_rdk_parser_h264.h
#ifndef GST_RDK_PARSER_H264_H
#define GST_RDK_PARSER_H264_H

#include <gst/gst.h>

G_BEGIN_DECLS

typedef struct avc_config_record
{
    // Flag to indicate if the record has been initialized
    gboolean initialized;

    guint8 configurationVersion;
    guint8 AVCProfileIndication;
    guint8 profile_compatibility;
    guint8 level_idc;
    guint8 lengthSizeMinusOne;
    guint8 numOfSequenceParameterSets;
    guint8 numOfPictureParameterSets;
} avc_config_record;

// Declare prototypes for the H264 functions
void parse_sps(const guint8 *data, gsize size, GstElement *element);
void parse_pps(const guint8 *data, gsize size, GstElement *element);
gboolean gst_rdk_parse_avc_config_record(const guint8 *data, gsize size, avc_config_record* record);
gboolean gst_rdk_create_sps_pps_buffer(GstElement *parser, avc_config_record* record, guint8* data, gsize size, GstBuffer** pp_sps_pps_buf);
gboolean gst_rdk_parse_convert_to_annex_b(GstElement *parser, avc_config_record* record, GstBuffer *inbuf);
gboolean gst_rdk_parser_change_header_to_start_code(guint8* ptr_nalu, guint8 header_size);

G_END_DECLS

#endif // GST_RDK_PARSER_H264_H