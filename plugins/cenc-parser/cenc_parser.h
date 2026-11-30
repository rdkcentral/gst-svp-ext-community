#include <gst/gst.h>
#include <gst/gstbin.h>

#define GST_TYPE_CENC_DATA_PARSER (cenc_data_parser_get_type())
GType cenc_data_parser_get_type(void);

typedef struct _CencDataParser {
    GstBin parent;
    GstElement *capsfilter_in;
    GstElement *capsfilter_out;
    GstElement *cenctransform_in;
    GstElement *cenctransform_out;
    GstElement *parser;
    GstElement *q1;
    GstElement *q2;
} CencDataParser;

