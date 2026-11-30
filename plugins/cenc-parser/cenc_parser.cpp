#include <stdio.h>
#include <gst/gst.h>
#include <gst/gstbin.h>

#include "cenc_parser.h"

G_DECLARE_FINAL_TYPE(CencDataParser, cenc_data_parser, GST, CENC_DATA_PARSER, GstBin)
G_DEFINE_TYPE(CencDataParser, cenc_data_parser, GST_TYPE_BIN);

static gboolean areEncryptedCaps(const GstCaps* caps)
{
    GstStructure* structure = gst_caps_get_structure(caps, 0);
    if (!structure)
        return FALSE;
    return gst_structure_has_name(structure, "application/x-cenc") || gst_structure_has_name(structure, "application/x-webm-enc");
}

static const gchar* get_media_type_from_caps(GstCaps* caps)
{
    GstStructure* structure = gst_caps_get_structure(caps, 0);
    if (!structure)
        return NULL;

    const gchar* name = gst_structure_get_name(structure);

    if (g_strcmp0(name, "application/x-cenc") == 0 || g_strcmp0(name, "application/x-webm-enc") == 0) {
        return gst_structure_get_string(structure, "original-media-type");
    }

    return name;
}

static GstPadProbeReturn on_caps_event(GstPad* pad, GstPadProbeInfo* info, gpointer user_data)
{
    CencDataParser* self = GST_CENC_DATA_PARSER(user_data);
    GstEvent* event = GST_PAD_PROBE_INFO_EVENT(info);
    GstPadProbeReturn retVal = GST_PAD_PROBE_OK;

    GST_DEBUG_OBJECT(self, "Received event: %s\n", GST_EVENT_TYPE_NAME(event));

    if (GST_EVENT_TYPE(event) == GST_EVENT_CAPS) {
        GstCaps* caps;
        gst_event_parse_caps(event, &caps);
        gchar* caps_str = gst_caps_to_string(caps);

        GST_INFO_OBJECT(self, "Received CAPS: %s\n", caps_str);

        if (self->parser) {
            g_object_set (self->cenctransform_in, "encrypted", areEncryptedCaps(caps), NULL);
            g_object_set (self->cenctransform_out, "encrypted", areEncryptedCaps(caps), NULL);
            GST_DEBUG_OBJECT(self, "Parser already selected\n");
            g_free(caps_str);
            return retVal;
        }

        /* Decide parser based on media type */
        const gchar* media_type = get_media_type_from_caps(caps);
        if (!media_type) {
            GST_ERROR_OBJECT(self, "Failed to determine media type from caps\n");
            g_free(caps_str);
            return GST_PAD_PROBE_DROP;
        }

        if (g_strcmp0(media_type, "video/x-h264") == 0) {
            GST_INFO_OBJECT(self, "Selecting H.264 parser\n");
            self->parser = gst_element_factory_make("h264parse", "h264_parser");
        } else if (g_strcmp0(media_type, "video/x-h265") == 0) {
            GST_INFO_OBJECT(self, "Selecting H.265 parser\n");
            self->parser = gst_element_factory_make("h265parse", "h265_parser");
#ifdef ENABLE_EXTENDED_CODECS
        } else if (g_strcmp0(media_type, "video/x-vp9") == 0) {
            GST_INFO_OBJECT(self, "Selecting VP9 parser\n");
            self->parser = gst_element_factory_make("vp9parse", "vp9_parser");
        } else if (g_strcmp0(media_type, "video/x-av1") == 0) {
            GST_INFO_OBJECT(self, "Selecting AV1 parser\n");
            self->parser = gst_element_factory_make("av1parse", "av1_parser");
#endif
        } else {
            GST_ERROR_OBJECT(self, "No parser available for media type: %s\n", media_type);
            g_free(caps_str);
            return GST_PAD_PROBE_DROP;
        }

        if( self->parser == NULL ) {
            GST_ERROR_OBJECT(self, "Failed to create parser element\n");
            g_free(caps_str);
            return GST_PAD_PROBE_DROP;
        }

        g_object_set (self->cenctransform_in, "encrypted", areEncryptedCaps(caps), NULL);
        g_object_set (self->cenctransform_out, "encrypted", areEncryptedCaps(caps), NULL);

        g_free(caps_str);


        /* Add and link new parser */
        gst_bin_add(GST_BIN(self), self->parser);
        GstPad *capsfilter_in_src = gst_element_get_static_pad(self->capsfilter_in, "src" );
        GstPad *cenctransform_in_sink = gst_element_get_static_pad(self->cenctransform_in, "sink" );
        GstPad *cenctransform_in_src = gst_element_get_static_pad(self->cenctransform_in, "src" );

        GstPad *parser_sink = gst_element_get_static_pad(self->parser, "sink" );
        GstPad *parser_src = gst_element_get_static_pad(self->parser, "src" );

        GstPad *cenctransform_out_sink = gst_element_get_static_pad(self->cenctransform_out, "sink" );
        GstPad *cenctransform_out_src = gst_element_get_static_pad(self->cenctransform_out, "src" );

        GstPad *capsfilter_out_sink = gst_element_get_static_pad(self->capsfilter_out, "sink" );

        GstPadLinkReturn r = GST_PAD_LINK_OK;

        // Connect caps filter to cenctransform_in
        r = gst_pad_link( capsfilter_in_src, cenctransform_in_sink );
        if(r != GST_PAD_LINK_OK) {
            GST_ERROR_OBJECT(self, "Failed to link capsfilter_in->cenctransform_in: %d\n", r);
            gst_object_unref(capsfilter_in_src);
            gst_object_unref(cenctransform_in_sink);
            gst_object_unref(cenctransform_in_src);
            gst_object_unref(parser_sink);
            gst_object_unref(parser_src);
            gst_object_unref(cenctransform_out_sink);
            gst_object_unref(cenctransform_out_src);
            gst_object_unref(capsfilter_out_sink);
            gst_bin_remove(GST_BIN(self), self->parser);
            self->parser=NULL;
            return GST_PAD_PROBE_DROP;
        }

        // Connect cenctransform to parser
        r = gst_pad_link( cenctransform_in_src, parser_sink );
        if(r != GST_PAD_LINK_OK) {
            GST_ERROR_OBJECT(self, "Failed to link cenctransform_in->parser: %d\n", r);
            gst_pad_unlink( capsfilter_in_src, cenctransform_in_sink );
            gst_object_unref(capsfilter_in_src);
            gst_object_unref(cenctransform_in_sink);
            gst_object_unref(cenctransform_in_src);
            gst_object_unref(parser_sink);
            gst_object_unref(parser_src);
            gst_object_unref(cenctransform_out_sink);
            gst_object_unref(cenctransform_out_src);
            gst_object_unref(capsfilter_out_sink);
            gst_bin_remove(GST_BIN(self), self->parser);
            self->parser=NULL;
            return GST_PAD_PROBE_DROP;
        }

        // Connect parser to cenctransform
        r = gst_pad_link( parser_src, cenctransform_out_sink );
        if(r != GST_PAD_LINK_OK) {
            GST_ERROR_OBJECT(self, "Failed to link parser->cenctransform_out: %d\n", r);
            gst_pad_unlink( cenctransform_in_src, parser_sink );
            gst_pad_unlink( capsfilter_in_src, cenctransform_in_sink );
            gst_object_unref(capsfilter_in_src);
            gst_object_unref(cenctransform_in_sink);
            gst_object_unref(cenctransform_in_src);
            gst_object_unref(parser_sink);
            gst_object_unref(parser_src);
            gst_object_unref(cenctransform_out_sink);
            gst_object_unref(cenctransform_out_src);
            gst_object_unref(capsfilter_out_sink);
            gst_bin_remove(GST_BIN(self), self->parser);
            self->parser=NULL;
            return GST_PAD_PROBE_DROP;
        }

        // Connect cenctransform to capsfilter
        r = gst_pad_link( cenctransform_out_src, capsfilter_out_sink );
        if(r != GST_PAD_LINK_OK) {
            GST_ERROR_OBJECT(self, "Failed to link cenctransform_out->capsfilter_out: %d\n", r);
            gst_pad_unlink( parser_src, cenctransform_out_sink );
            gst_pad_unlink( cenctransform_in_src, parser_sink );
            gst_pad_unlink( capsfilter_in_src, cenctransform_in_sink );
            gst_object_unref(capsfilter_in_src);
            gst_object_unref(cenctransform_in_sink);
            gst_object_unref(cenctransform_in_src);
            gst_object_unref(parser_sink);
            gst_object_unref(parser_src);
            gst_object_unref(cenctransform_out_sink);
            gst_object_unref(cenctransform_out_src);
            gst_object_unref(capsfilter_out_sink);
            gst_bin_remove(GST_BIN(self), self->parser);
            self->parser=NULL;
            return GST_PAD_PROBE_DROP;
        }

        gst_object_unref(capsfilter_in_src);
        gst_object_unref(cenctransform_in_sink);
        gst_object_unref(cenctransform_in_src);
        gst_object_unref(parser_sink);
        gst_object_unref(parser_src);
        gst_object_unref(cenctransform_out_sink);
        gst_object_unref(cenctransform_out_src);
        gst_object_unref(capsfilter_out_sink);

        gst_element_sync_state_with_parent(self->capsfilter_in);
        gst_element_sync_state_with_parent(self->cenctransform_in);
        gst_element_sync_state_with_parent(self->parser);
        gst_element_sync_state_with_parent(self->cenctransform_out);
        gst_element_sync_state_with_parent(self->capsfilter_out);
    }

    return retVal;
}

/* Initialize CencDataParser */
static void cenc_data_parser_init(CencDataParser* self)
{
    self->capsfilter_in = gst_element_factory_make("capsfilter", "capsfilter_in_pad");
    self->capsfilter_out = gst_element_factory_make("capsfilter", "capsfilter_out_pad");
    self->cenctransform_in = gst_element_factory_make("cenc_transform", "cenc_transform_in");
    self->cenctransform_out = gst_element_factory_make("cenc_transform", "cenc_transform_out");
    self->parser = NULL;

    if (!self->capsfilter_in || !self->capsfilter_out || !self->cenctransform_in || !self->cenctransform_out) {
        GST_ERROR_OBJECT(self, "Failed to create required elements\n");
        if (self->capsfilter_in) gst_object_unref(self->capsfilter_in);
        if (self->capsfilter_out) gst_object_unref(self->capsfilter_out);
        if (self->cenctransform_in) gst_object_unref(self->cenctransform_in);
        if (self->cenctransform_out) gst_object_unref(self->cenctransform_out);
        return;
    }

    GstCaps* caps_in = gst_caps_from_string("application/x-cenc, original-media-type=(string)video/x-h264; "
                                            "application/x-cenc, original-media-type=(string)video/x-h265; "
#ifdef ENABLE_EXTENDED_CODECS
                                            "application/x-cenc, original-media-type=(string)video/x-vp9; "
                                            "application/x-cenc, original-media-type=(string)video/x-av1; "
                                            "video/x-vp9; video/x-av1"
#endif
                                            "video/x-h264; video/x-h265; ");
    GstCaps* caps_out = gst_caps_from_string("application/x-cenc, original-media-type=(string)video/x-h264,"
                        "parsed=(boolean)true, stream-format={byte-stream}; "
                        "application/x-cenc, original-media-type=(string)video/x-h265,"
                        "parsed=(boolean)true, stream-format={byte-stream}; "
#ifdef ENABLE_EXTENDED_CODECS
                        "application/x-cenc, original-media-type=(string)video/x-vp9,"
                        "parsed=(boolean)true; "
                        "application/x-cenc, original-media-type=(string)video/x-av1,"
                        "parsed=(boolean)true; "
                        "video/x-vp9, parsed=(boolean)true; "
                        "video/x-av1, parsed=(boolean)true"
#endif
                        "video/x-h264, parsed=(boolean)true, stream-format=byte-stream; "
                        "video/x-h265, parsed=(boolean)true, stream-format=byte-stream; "
                    );

    g_object_set(self->capsfilter_in, "caps", caps_in, NULL);
    g_object_set(self->capsfilter_out, "caps", caps_out, NULL);

    gst_caps_unref(caps_in);
    gst_caps_unref(caps_out);

    /* Add elements to bin */
    gst_bin_add_many(GST_BIN(self), self->capsfilter_in, self->cenctransform_in, self->cenctransform_out, self->capsfilter_out, NULL);

    /* Link elements */

    /* Attach pad probe to detect caps events */
    GstPad* sink_pad = gst_element_get_static_pad(self->capsfilter_in, "sink");
    gst_pad_add_probe(sink_pad, GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM, on_caps_event, self, NULL);
    gst_object_unref(sink_pad);


    /* Ghost pads for bin */
    GstPad* src_bin_pad = gst_element_get_static_pad(self->capsfilter_out, "src");
    GstPad* bin_src_pad = gst_ghost_pad_new("src", src_bin_pad);
    gst_element_add_pad(GST_ELEMENT(self), bin_src_pad);
    gst_object_unref(src_bin_pad);

    GstPad* sink_bin_pad = gst_element_get_static_pad(self->capsfilter_in, "sink");
    GstPad* bin_sink_pad = gst_ghost_pad_new("sink", sink_bin_pad);
    gst_element_add_pad(GST_ELEMENT(self), bin_sink_pad);
    gst_object_unref(sink_bin_pad);

}

#define STATIC_CAPS 1
/* Class initialization function */
static void cenc_data_parser_class_init(CencDataParserClass* klass)
{
    GstElementClass* element_class = GST_ELEMENT_CLASS(klass);

    GST_DEBUG("Initializing CencDataParser class\n");

    /* Set element metadata */
    gst_element_class_set_static_metadata(element_class,
                                          "Cenc Data Parser",
                                          "Codec/Parser",
                                          "Parses encrypted Video streams",
                                          "douglas_adler2@comcast.com");

#if STATIC_CAPS
    /* Define accepted sink caps */
    GstCaps* sink_caps = gst_caps_from_string(
                             "application/x-cenc, original-media-type=(string)video/x-h264; "
                             "application/x-cenc, original-media-type=(string)video/x-h265; "
#ifdef ENABLE_EXTENDED_CODECS
                             "application/x-cenc, original-media-type=(string)video/x-vp9; "
                             "application/x-cenc, original-media-type=(string)video/x-av1; "
                             "video/x-vp9; "
                             "video/x-av1; "
#endif
                             "video/x-h264; "
                             "video/x-h265; ");

    GstPadTemplate* sink_template = gst_pad_template_new("sink", GST_PAD_SINK, GST_PAD_ALWAYS, sink_caps);
    gst_element_class_add_pad_template(element_class, sink_template);
    gst_caps_unref(sink_caps);

    /* Define output caps */
    GstCaps* src_caps = gst_caps_from_string(
                            "application/x-cenc, original-media-type=(string)video/x-h264, parsed=(boolean)true, stream-format=byte-stream; "
                            "application/x-cenc, original-media-type=(string)video/x-h265, parsed=(boolean)true, stream-format=byte-stream; "
#ifdef ENABLE_EXTENDED_CODECS
                            "application/x-cenc, original-media-type=(string)video/x-vp9, parsed=(boolean)true; "
                            "application/x-cenc, original-media-type=(string)video/x-av1, parsed=(boolean)true; "
                            "video/x-vp9, parsed=(boolean)true; "
                            "video/x-av1, parsed=(boolean)true;"
#endif
                            "video/x-h264, parsed=(boolean)true, stream-format=byte-stream; "
                            "video/x-h265, parsed=(boolean)true, stream-format=byte-stream; ");

    GstPadTemplate* src_template = gst_pad_template_new("src", GST_PAD_SRC, GST_PAD_ALWAYS, src_caps);
    gst_element_class_add_pad_template(element_class, src_template);
    gst_caps_unref(src_caps);
#endif //   STATIC_CAPS

    return;
}

