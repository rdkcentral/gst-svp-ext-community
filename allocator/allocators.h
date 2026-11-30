/*
##
# Copyright 2023 Comcast Cable Communications Management, LLC
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# SPDX-License-Identifier: Apache-2.0
#
##
*/
#ifndef ALLOCATORS_H
#define ALLOCATORS_H

#include <cstdint>
#include <cstdio>

#include "rdk_svp_allocator.h"


class Allocator {
public:
    Allocator() {}
    virtual ~Allocator() {}

    virtual void*       alloc(GstRdkMemory * mem, size_t requestedSize) = 0;
    virtual void        free(GstRdkMemory * mem) = 0;

    virtual void*       map(GstRdkMemory * mem) = 0;
    virtual void        unmap(GstRdkMemory * mem) = 0;

    virtual gboolean    writeData(GstRdkMemory * mem, size_t dest_offset, void* data, size_t src_offset, size_t size) = 0;

    virtual gboolean    IsSecureAllocation(GstRdkMemory* mem) { return mem->is_secure; };

    virtual void    setUserData(void * pData) { return; }

    virtual gboolean    wrap(GstRdkMemory* mem, MemHandle handle) = 0;

    virtual gboolean    get_available_memory(size_t * free_mem) = 0;

    virtual void flush() {};

    virtual void revoke() {};

protected:
    virtual void        logAllocation(void* data, size_t requestedSize) { return; };

    void                setIsSecure(bool isSecure) { _isSecure = isSecure; }
    gboolean            getIsSecure() { return _isSecure; }
    
protected:
    gboolean _isSecure;
};

class LocalAllocator : public Allocator {
public:
    LocalAllocator();
    virtual ~LocalAllocator();

    void*   alloc(GstRdkMemory * mem, size_t requestedSize) override;
    void    free(GstRdkMemory * mem) override;

    void*   map(GstRdkMemory * mem) override;
    void    unmap(GstRdkMemory * mem) override;

    gboolean writeData(GstRdkMemory * mem, size_t dest_offset, void* data, size_t src_offset, size_t size) override;

    void    logAllocation(void* data, size_t requestedSize) override;

    virtual gboolean    wrap(GstRdkMemory* mem, MemHandle handle) override;

    virtual gboolean    get_available_memory(size_t * free_mem) override;
};


#endif // ALLOCATORS_H
