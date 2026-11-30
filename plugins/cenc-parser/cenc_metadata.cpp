#include <gst/gst.h>
#include <stdio.h>

#include "cenc_metadata.h"

GType gst_cenc_parser_meta_api_get_type(void)
{
    static GType            type        = 1;
    static const gchar*     tags[]      = { CENC_PARSER_TAG, NULL };

    if(type == 1) {
        type = gst_meta_api_type_register(META_CENC_PARSER_API, tags);
    }

    return type;
}

static gboolean gst_cenc_parser_meta_init(GstMeta *meta, gpointer params, GstBuffer *buffer)
{
    GstCencParserMeta *cenc_parser_meta = (GstCencParserMeta *)meta;
    cenc_parser_meta->original_size = 0;

    return TRUE;
}

static gboolean gst_cenc_parser_meta_transform(GstBuffer *dest_buf, GstMeta *src_meta, GstBuffer *src_buf, GQuark type, gpointer data)
{
    GST_DEBUG("%s: dest_buf(%p) - src_meta(%p)\n", __func__, dest_buf, src_meta );
    if( dest_buf && src_meta ) {
        GstCencParserMeta* src_cenc_parser_meta = (GstCencParserMeta *)src_meta;
        GstCencParserMeta* dest_cenc_parser_meta = gst_buffer_add_cenc_parser_metadata(dest_buf, src_cenc_parser_meta);

        return (dest_cenc_parser_meta != NULL) ? TRUE:FALSE;
    }

    GST_ERROR("%s: dest_buf(%p) or src_meta(%p) invalid\n", __func__, dest_buf, src_meta );

    return FALSE;
}

static void gst_cenc_parser_meta_free(GstMeta *meta, GstBuffer *buffer)
{
    GstCencParserMeta *cenc_parser_meta = (GstCencParserMeta *)meta;
    cenc_parser_meta->original_size = 0;
}

const GstMetaInfo *gst_cenc_parser_meta_get_info(void)
{
    static const GstMetaInfo* meta_info = NULL;

    if(meta_info == NULL ) {
        GType type = GST_META_CENC_PARSER_API_TYPE;
        const gchar* impl = META_CENC_PARSER;
        gsize size = sizeof(GstCencParserMeta);
        if(type == 0) {
            g_print("ERROR: gst_cenc_parser_meta_get_info: gst_meta_api_type_register failed\n");
        }
        meta_info = gst_meta_register(type,
                                      impl,
                                      size,
                                      gst_cenc_parser_meta_init,
                                      gst_cenc_parser_meta_free,
                                      gst_cenc_parser_meta_transform);
    }

    return meta_info;
}

// Entry functions

//  Add the original size to the GstBuffer as a meta data
GstCencParserMeta* gst_buffer_add_cenc_parser_metadata(GstBuffer * buffer, GstCencParserMeta* meta)
{
    GstCencParserMeta* pCENCParserMeta =
        (GstCencParserMeta *)gst_buffer_add_meta(buffer,
                GST_META_CENC_PARSER_INFO,
                NULL);
    if (pCENCParserMeta != NULL) {
        pCENCParserMeta->original_size = meta->original_size;
    }
    else {
        GST_ERROR("ERROR: gst_buffer_add_cenc_parser_metadata: gst_buffer_add_meta failed\n");
    }

    return pCENCParserMeta;
}

// Get the original size from the GstBuffer
GstCencParserMeta* gst_buffer_get_cenc_parser_metadata(GstBuffer* buffer)
{
    GstCencParserMeta* retVal = (GstCencParserMeta*)gst_buffer_get_cenc_parser_meta(buffer);
    if(retVal == NULL) {
        GST_ERROR("ERROR: gst_buffer_get_cenc_parser_metadata: gst_buffer_get_cenc_parser_meta failed\n");
    }

    return retVal;
}

