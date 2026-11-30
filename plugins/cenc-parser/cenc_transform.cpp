/*
 * Copyright (C) 2025 RDK Management
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "cenc_metadata.h"
#include "cenc_transform.h"
#include "gst_rdk_protection_info.h"

#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <gst/base/gstbytewriter.h>
#include <vector>

#include <stdio.h>
#include <string.h>

static GstFlowReturn cenc_transform_ip(GstBaseTransform* base, GstBuffer* buf);

GST_DEBUG_CATEGORY_STATIC(cenc_transform_debug);
#define GST_CAT_DEFAULT cenc_transform_debug

#define _do_init                                  \
    GST_DEBUG_CATEGORY_INIT(cenc_transform_debug, \
        "cenc_transform",                         \
        0,                                        \
        "cenc_transform element");

#define cenc_transform_parent_class parent_class
G_DEFINE_TYPE_WITH_CODE(Cenc_Transform, cenc_transform, GST_TYPE_BASE_TRANSFORM, _do_init);

/* properties */
enum {
    PROP_0,
    PROP_ENCRYPTED,
};


static void cenc_transform_set_property(GObject* object, guint prop_id,
                                        const GValue* value, GParamSpec* pspec);
static void cenc_transform_get_property(GObject* object, guint prop_id,
                                        GValue* value, GParamSpec* pspec);
static void cenc_transform_finalize(GObject* object);
static GstCaps* cenc_transform_transform_caps(GstBaseTransform* base, GstPadDirection direction, GstCaps* caps, GstCaps* filter);

static void cenc_transform_class_init(Cenc_TransformClass* klass)
{
    GObjectClass* gobject_class;
    GstElementClass* gstelement_class;
    GstBaseTransformClass* trans_class;

    // Object
    gobject_class = G_OBJECT_CLASS(klass);
    gobject_class->set_property = cenc_transform_set_property;
    gobject_class->get_property = cenc_transform_get_property;
    gobject_class->finalize     = cenc_transform_finalize;

    /* define properties */
    g_object_class_install_property (gobject_class, PROP_ENCRYPTED,
                                     g_param_spec_boolean ("encrypted", "Encrypted",
                                             "Whether encrypted or not, default is encrypted",
                                             TRUE, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));

    // Element
    gstelement_class = GST_ELEMENT_CLASS(klass);

    GstPadTemplate* tmpl_src = gst_pad_template_new("src", GST_PAD_SRC, GST_PAD_ALWAYS, gst_caps_from_string("ANY"));
    gst_element_class_add_pad_template(GST_ELEMENT_CLASS(klass), tmpl_src);

    GstPadTemplate* tmpl_sink = gst_pad_template_new("sink", GST_PAD_SINK, GST_PAD_ALWAYS, gst_caps_from_string("ANY"));
    gst_element_class_add_pad_template(GST_ELEMENT_CLASS(klass), tmpl_sink);

    gst_element_class_set_static_metadata(gstelement_class,
                                          "Transform",
                                          "Generic",
                                          "Manage CENC metadata pre and post parsing",
                                          "james.dowdells@sky.uk");

    // Transform
    trans_class = GST_BASE_TRANSFORM_CLASS(klass);
    trans_class->transform_ip = cenc_transform_ip;
    trans_class->transform_caps = GST_DEBUG_FUNCPTR(cenc_transform_transform_caps);
}

static void cenc_transform_init(Cenc_Transform* filter)
{
    GstBaseTransform* trans = GST_BASE_TRANSFORM(filter);
    gst_base_transform_set_gap_aware(trans, TRUE);
    gst_base_transform_set_prefer_passthrough(trans, TRUE);

    filter->input_filter = TRUE;
    filter->codec_type = NULL;
    filter->encrypted = TRUE;
}

static void cenc_transform_set_property(GObject* object, guint prop_id,
                                        const GValue* value, GParamSpec* pspec)
{
    Cenc_Transform* transform = CENC_TRANSFORM(object);
    GST_INFO_OBJECT(transform, "CencTransform set_property called");

    switch (prop_id) {
    // Install element properties here....

    case PROP_ENCRYPTED:
        transform->encrypted = g_value_get_boolean (value);
        GST_INFO_OBJECT(transform, "CencTransform set_property PROP_ENCRYPTED:  %s", transform->encrypted?"TRUE":"FALSE" );
        break;

    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
        break;
    }
}

static void cenc_transform_get_property(GObject* object, guint prop_id, GValue* value, GParamSpec* pspec)
{
    Cenc_Transform* transform = CENC_TRANSFORM(object);
    GST_INFO_OBJECT(transform, "CencTransform get_property called");

    switch (prop_id) {
    // Install element properties here....

    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
        break;
    }
}

static void cenc_transform_finalize(GObject* object)
{
    Cenc_Transform* transform = CENC_TRANSFORM(object);

    if (transform->codec_type) {
        g_free(transform->codec_type);
        transform->codec_type = NULL;
    }

    G_OBJECT_CLASS(cenc_transform_parent_class)->finalize(object);
}

static bool AdjustProtectionInfo(Cenc_Transform* cenc_caps, GstBuffer* buf, GstBuffer* out_buf, unsigned int added_size)
{
    GstProtectionMeta* gpm;
    GstProtectionMeta* protectionMeta = reinterpret_cast<GstProtectionMeta*>(gst_buffer_get_protection_meta(buf));

    GstStructure* protectionInfo;

    GST_DEBUG_OBJECT(cenc_caps, "%s: Transform: %p, Original buf: %p, Out buf: %p, new size = %d\n", __func__, cenc_caps, buf, out_buf, added_size);

    if (protectionMeta) {
        protectionInfo = gst_structure_copy(protectionMeta->info);
    } else {
        GST_DEBUG_OBJECT(cenc_caps, "No protection meta found for buffer %p\n", buf);
        return FALSE;
    }

    if (protectionInfo && buf) {
        ProtectionInfo info = { 0 };
        parse_protection_info(protectionInfo, &info);

        // Get the subsample map from the protection info at index 0
        guint16 clearSize = 0;
        guint32 encryptedSize = 0;
        if (get_subsample_info(&info, 0, &clearSize, &encryptedSize)) {
            GST_DEBUG_OBJECT(cenc_caps, "Got subsample info clear %u, encrypted %u\n", clearSize, encryptedSize);
        } else {
            GST_ERROR_OBJECT(cenc_caps, "Failed to get subsample info\n");
        }

        clearSize += added_size;

        // Edit the subsample map at index 0
        if (edit_subsample_map(&info, 0, clearSize, encryptedSize)) {
            GST_DEBUG_OBJECT(cenc_caps, "Edited subsample map\n");
        } else {
            GST_ERROR_OBJECT(cenc_caps, "Failed to edit subsample map\n");
        }

        // Replace the subsample map in the protection info
        gst_structure_remove_field(protectionInfo, "subsamples");
        gst_structure_set(protectionInfo, "subsamples", GST_TYPE_BUFFER, info.subSampleMap, NULL);

        gpm = gst_buffer_add_protection_meta(out_buf, protectionInfo);

        if (!gpm) {
            GST_ERROR_OBJECT(cenc_caps, "failed to modify sub sample map\n");
        }
        release_protection_info(&info);
    } else {
        GST_DEBUG_OBJECT(cenc_caps, "Input Buffer has no protection info meta");
        return FALSE;
    }

    return TRUE;
}

static GstFlowReturn cenc_transform_ip(GstBaseTransform* base, GstBuffer* buf)
{
    Cenc_Transform* cenc_filter = CENC_TRANSFORM(base);

    /* always return the input as output buffer */

    GST_DEBUG_OBJECT(cenc_filter, "CencTransform transform_ip called");

    // Get the caps for this element
    GstCaps* caps = NULL;
    GstPad* pad = GST_BASE_TRANSFORM_SINK_PAD(base);
    if (pad) {
        caps = gst_pad_get_current_caps(pad);
    }

    if (caps) {
        //
        // Print the caps
        //
        char* caps_str = gst_caps_to_string(caps);
        GST_DEBUG_OBJECT(cenc_filter, "CencTransform caps: %s\n", caps_str);

        // Check to see if the caps contain the parsed field
        if (strstr(caps_str, "parsed: true") != NULL || strstr(caps_str, "parsed=(boolean)true") != NULL) {
            GST_DEBUG_OBJECT(cenc_filter, "CencTransform parsed field found, assume output filter\n");

            if (cenc_filter->input_filter != FALSE) {
                GST_ERROR("CencTransform OUT FILTER  MISMATCH !!!\n");
            }
        } else {
            GST_DEBUG_OBJECT(cenc_filter, "CencTransform parsed field NOT found, assume input filter\n");
            if (cenc_filter->input_filter != TRUE) {
                GST_ERROR("CencTransform IN FILTER  MISMATCH !!!\n");
            }
        }
        g_free(caps_str);

    } else {
        GST_WARNING_OBJECT(cenc_filter, "CencTransform no caps available\n");
    }

    if (cenc_filter->input_filter) {
        GstCencParserMeta md;

        GST_INFO_OBJECT(cenc_filter, "CENC TRANSFORM: INPUT\n");
        md.original_size = gst_buffer_get_size(buf);

        // Add the cenc parser metadata to the buffer
        GstCencParserMeta* cenc_parser_meta = gst_buffer_add_cenc_parser_metadata(buf, &md);

        if (cenc_parser_meta) {
            GST_DEBUG_OBJECT(cenc_filter, "CencTransform (INPUT) added cenc parser metadata\n");
        } else {
            GST_WARNING_OBJECT(cenc_filter, "CencTransform (INPUT) failed to add cenc parser metadata\n");
        }
    } else {
        // Get the original size from the buffer
        GST_INFO_OBJECT(cenc_filter, "CENC TRANSFORM: OUTPUT\n");
        if (buf) {

            GstCencParserMeta* p = (GstCencParserMeta*)gst_buffer_get_meta(buf, GST_META_CENC_PARSER_API_TYPE);
            if (p) {
                GstBuffer* new_buf;
                new_buf = gst_buffer_new();

                GST_DEBUG_OBJECT(cenc_filter, "CencTransform (OUTPUT) Meta data: original size = %d, buffer size = %d, added data size = %d\n",
                                 p->original_size, gst_buffer_get_size(buf), gst_buffer_get_size(buf) - p->original_size);

                AdjustProtectionInfo(cenc_filter, buf, new_buf, gst_buffer_get_size(buf) - p->original_size);

                gpointer state = NULL;
                GstMeta* meta;

                while ((meta = gst_buffer_iterate_meta_filtered(buf, &state, GST_PROTECTION_META_API_TYPE))) {
                    gst_buffer_remove_meta(buf, meta);
                    state = NULL; // reset this when removing from the list of the loop screws up
                }
                gst_buffer_copy_into(buf, new_buf, GST_BUFFER_COPY_META, 0, -1);

                GST_INFO_OBJECT(cenc_filter, "CENC TRANSFORM:  PTS is %llu DTS is %llu \n", GST_BUFFER_PTS(buf), GST_BUFFER_DTS(buf));
                gst_buffer_unref(new_buf);
            }
        } else {
            GST_WARNING_OBJECT(cenc_filter, "CencTransform (OUTPUT) Missing meta data buffer!!!\n");
        }
    }

    return GST_FLOW_OK;
}

static gboolean cenc_transform_is_pad_linked(GstBaseTransform* base, GstPadDirection direction)
{
    // Is the pad connected?
    GstPad* pad = NULL;
    if (direction == GST_PAD_SINK) {
        // This is the sink pad of the transform filter
        pad = GST_BASE_TRANSFORM_SINK_PAD(base);
    } else {
        // This is the source pad of the transform filter
        pad = GST_BASE_TRANSFORM_SRC_PAD(base);
    }
    if (pad) {
        if (!gst_pad_is_linked(pad)) {
            // Not yet connected.  Return the base caps of the pad.
            return FALSE;
        } else {
            GST_DEBUG_OBJECT(base, "This pad is linked...%" GST_PTR_FORMAT, pad);
            return TRUE;
        }
    }

    return FALSE;
}

static GstCaps* cenc_transform_default_transform_caps(Cenc_Transform* cenc_filter, GstPadDirection direction, GstCaps* caps, GstCaps* filter)
{
    GstCaps* ret;

    GST_INFO_OBJECT(cenc_filter, "identity from: caps %" GST_PTR_FORMAT, caps);
    GST_INFO_OBJECT(cenc_filter, "identity from: filter %" GST_PTR_FORMAT, filter);

    if (!cenc_transform_is_pad_linked(GST_BASE_TRANSFORM(cenc_filter), direction)) {
        ret = gst_caps_ref(caps);
        GST_INFO_OBJECT(cenc_filter, "Unlinked returning base caps %" GST_PTR_FORMAT, ret);
        return ret;
    } else {
        GST_INFO_OBJECT(cenc_filter, "This pad is linked...\n");
    }

    // We are linked
    if (filter) {
        ret = gst_caps_intersect_full(filter, caps, GST_CAPS_INTERSECT_FIRST);
        GST_DEBUG_OBJECT(cenc_filter, "Caps intersect %" GST_PTR_FORMAT " and %" GST_PTR_FORMAT " = %" GST_PTR_FORMAT, filter, caps, ret);
    } else {
        GST_INFO_OBJECT(cenc_filter, "No filter caps returning base caps %" GST_PTR_FORMAT, caps);
        ret = gst_caps_ref(caps);
    }
    return ret;
}

static GstCaps* cenc_transform_transform_caps(GstBaseTransform* base, GstPadDirection direction, GstCaps* caps, GstCaps* filter)
{
    Cenc_Transform* cenc_filter = CENC_TRANSFORM(base);
    GstCaps* ret = NULL;

    GST_DEBUG_OBJECT(cenc_filter, "%s\n", __FUNCTION__);

    // Print out the incoming caps
    char* caps_str = gst_caps_to_string(caps);
    GST_DEBUG_OBJECT(cenc_filter, "CencTransform transform_caps: caps: %s\n", caps_str);
    g_free(caps_str);

    // Use the default transform caps
    ret = cenc_transform_default_transform_caps(cenc_filter, direction, caps, filter);
    if (ret == NULL) {
        GST_ERROR_OBJECT(cenc_filter, "CencTransform transform_caps: failed to transform caps\n");
        return NULL;
    }
    if (!cenc_transform_is_pad_linked(base, direction)) {
        // Not yet connected no need to look into the caps for parse information
        GST_INFO_OBJECT(cenc_filter, "CencTransform transform_caps: not connected\n" );
        return ret;
    }

    //
    // now we transform application/x-cenc to video/x-h26X
    // because we are connecting to the h26X parser which
    // uses that as it's sink caps
    //
    GstCaps* modified_caps = NULL;
    char* s;
    s = gst_caps_to_string(ret);

    //
    // if we find parsed in the caps we can
    // say this is an output filter
    //
    if (strstr(s, "parsed")) {
        GST_INFO_OBJECT(cenc_filter, "CencTransform transform_caps: output filter\n" );
        cenc_filter->input_filter = FALSE;
    } else {
        GST_INFO_OBJECT(cenc_filter, "CencTransform transform_caps: input filter\n" );
    }

    const char* codec_prefix = NULL;
    size_t codec_prefix_len = 0;

    if (strstr(s, "video/x-h264")) {
        GST_INFO_OBJECT(cenc_filter, "CencTransform transform_caps: h264 mode\n");
        codec_prefix = "video/x-h264";
        codec_prefix_len = strlen("video/x-h264");
        if (cenc_filter->codec_type) g_free(cenc_filter->codec_type);
        cenc_filter->codec_type = g_strdup("video/x-h264");
    } else if (strstr(s, "video/x-h265")) {
        GST_INFO_OBJECT(cenc_filter, "CencTransform transform_caps: h265 mode\n");
        codec_prefix = "video/x-h265";
        codec_prefix_len = strlen("video/x-h265");
        if (cenc_filter->codec_type) g_free(cenc_filter->codec_type);
        cenc_filter->codec_type = g_strdup("video/x-h265");
#ifdef ENABLE_EXTENDED_CODECS
    } else if (strstr(s, "video/x-vp9")) {
        GST_INFO_OBJECT(cenc_filter, "CencTransform transform_caps: vp9 mode\n");
        codec_prefix = "video/x-vp9";
        codec_prefix_len = strlen("video/x-vp9");
        if (cenc_filter->codec_type) g_free(cenc_filter->codec_type);
        cenc_filter->codec_type = g_strdup("video/x-vp9");
    } else if (strstr(s, "video/x-av1")) {
        GST_INFO_OBJECT(cenc_filter, "CencTransform transform_caps: av1 mode\n");
        codec_prefix = "video/x-av1";
        codec_prefix_len = strlen("video/x-av1");
        if (cenc_filter->codec_type) g_free(cenc_filter->codec_type);
        cenc_filter->codec_type = g_strdup("video/x-av1");
#endif
    } else {
        GST_WARNING_OBJECT(cenc_filter, "CencTransform transform_caps: unknown codec\n");
        modified_caps = gst_caps_from_string(s);
        goto done;
    }

    if (cenc_filter->input_filter) {
        if (strstr(s, "application/x-cenc," ) == NULL ) {
            modified_caps = gst_caps_from_string(s);
        } else {
            unsigned int len = strlen(s) + 256;
            char* tmp_str = (char*)malloc(len);

            if (tmp_str) {
                snprintf(tmp_str, len - 1, "%s, %s", codec_prefix, &s[strlen("application/x-cenc,")]);
                modified_caps = gst_caps_from_string(tmp_str);
                free(tmp_str);
            } else {
                modified_caps = gst_caps_from_string(s);
            }
        }
    } else {
        if (gst_caps_is_any(caps) || cenc_filter->encrypted == FALSE ) {
            modified_caps = gst_caps_from_string(s);
        } else {
            unsigned int len = strlen(s) + 256;
            char* tmp_str = (char*)malloc(len);

            if (tmp_str) {
                snprintf(tmp_str, len - 1, "application/x-cenc, %s", &s[codec_prefix_len + 1]);
                modified_caps = gst_caps_from_string(tmp_str);
                free(tmp_str);
            } else {
                modified_caps = gst_caps_from_string(s);
            }
        }
    }

done:
    gst_caps_unref(ret);
    ret = modified_caps;
    char* modcaps = gst_caps_to_string(ret);
    GST_DEBUG_OBJECT(cenc_filter, "CencTransform transform_caps: modified caps: %s\n", modcaps);
    if(modcaps)
        g_free(modcaps);

    if(s)
        g_free(s);

    return ret;
}
