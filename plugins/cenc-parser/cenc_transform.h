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

#ifndef __CENC_TRANSFORM_H__
#define __CENC_TRANSFORM_H__


#include <gst/gst.h>
#include <gst/base/gstbasetransform.h>

G_BEGIN_DECLS

#define CENC_TYPE_TRANSFORM             (cenc_transform_get_type())
#define CENC_TRANSFORM(obj)             (G_TYPE_CHECK_INSTANCE_CAST((obj),CENC_TYPE_TRANSFORM,Cenc_Transform))
#define CENC_TRANSFORM_CLASS(klass)     (G_TYPE_CHECK_CLASS_CAST((klass),CENC_TYPE_TRANSFORM,Cenc_TransformClass))
#define CENC_IS_TRANSFORM(obj)          (G_TYPE_CHECK_INSTANCE_TYPE((obj),CENC_TYPE_TRANSFORM))
#define CENC_IS_TRANSFORM_CLASS(klass)  (G_TYPE_CHECK_CLASS_TYPE((klass),CENC_TYPE_TRANSFORM))

typedef struct _Cenc_Transform Cenc_Transform;
typedef struct _Cenc_TransformClass Cenc_TransformClass;

/**
 * Cenc_Transform:
 *
 * The opaque #Cenc_Transform data structure.
 */
struct _Cenc_Transform {
    GstBaseTransform  trans;

    gboolean          input_filter;
    gchar*            codec_type;
    gboolean          encrypted;
};

struct _Cenc_TransformClass {
    GstBaseTransformClass trans_class;
};

G_GNUC_INTERNAL GType cenc_transform_get_type (void);

G_END_DECLS

#endif /* __CENC_TRANSFORM_H__ */

