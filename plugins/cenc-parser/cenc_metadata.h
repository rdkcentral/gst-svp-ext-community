#include <gst/gst.h>

#define META_CENC_PARSER_API     "GstCencParserMetaAPI"
#define META_CENC_PARSER         "GstCencParserMeta"
#define CENC_PARSER_TAG          "cenc_parser"

// Define a new GstMeta type to hold the data pointer
typedef struct _GstCencParserMeta {
    GstMeta     meta;
    gsize       original_size;
    GstBuffer*  codec_data;
} GstCencParserMeta;

#define CENC_PARSER_META_GET_SIZE(meta) ((GstCencParserMeta*)meta)->original_size
#define CENC_PARSER_META_SET_SIZE(meta, size) ((GstCencParserMeta*)meta)->original_size = (size)
#define CENC_PARSER_META_GET_CODEC_DATA(meta) ((GstCencParserMeta*)meta)->codec_data
#define CENC_PARSER_META_SET_CODEC_DATA(meta, data) ((GstCencParserMeta*)meta)->codec_data = (data)

// Protoypes
const GstMetaInfo *     gst_cenc_parser_meta_get_info(void);
GType                   gst_cenc_parser_meta_api_get_type(void);
GstCencParserMeta*      gst_buffer_add_cenc_parser(GstBuffer * buffer, void * handle);
void*                   gst_buffer_get_cenc_parser(GstBuffer* buffer);

// Macros
// GST Buffer Meta Data Extension for Secure Handle
// Add SVP Handle to GstBuffer as a meta data
#define GST_META_CENC_PARSER_API_TYPE    (gst_cenc_parser_meta_api_get_type())
#define GST_META_CENC_PARSER_INFO        (gst_cenc_parser_meta_get_info())

#define gst_buffer_get_cenc_parser_meta(b) \
    ((GstCencParserMeta*)gst_buffer_get_meta((b), GST_META_CENC_PARSER_API_TYPE))

// Entry functions

//  Add the original size to the GstBuffer as a meta data
GstCencParserMeta* gst_buffer_add_cenc_parser_metadata(GstBuffer * buffer, GstCencParserMeta* meta);

// Get the original size from the GstBuffer
GstCencParserMeta* gst_buffer_get_cenc_parser_metadata(GstBuffer* buffer);

