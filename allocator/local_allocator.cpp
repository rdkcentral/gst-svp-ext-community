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
#include <stdio.h>
#include <stdlib.h>

#include "allocators.h"
#include "gst_svp_logging.h"

// Flag to fake secure allocation
#define SECURE_ALLOC true

LocalAllocator::LocalAllocator()
{
    setIsSecure(SECURE_ALLOC);
}

LocalAllocator::~LocalAllocator()
{
}

void* LocalAllocator::alloc(GstRdkMemory* mem, size_t requestedSize)
{
    void* retVal = NULL;
    retVal = ::calloc(1, requestedSize);

    mem->data = retVal;
    mem->requestedSize = requestedSize;

    if(mem->data == NULL) {
        LOG(eError, "Failed to allocate memory %ld", mem->requestedSize);
    }
    mem->is_secure = getIsSecure();

    logAllocation(retVal, requestedSize);

    return retVal;
}

void LocalAllocator::free(GstRdkMemory* mem)
{
    if(mem->data != NULL) {
        ::free(mem->data);
        mem->data = NULL;
    }

    return;
}

void* LocalAllocator::map(GstRdkMemory* mem)
{
    return mem->data;
}

void LocalAllocator::unmap(GstRdkMemory* mem)
{
    return;
}

gboolean LocalAllocator::writeData(GstRdkMemory* mem, size_t dest_offset, void* data, size_t src_offset, size_t size)
{
    if(mem == NULL) {
        LOG(eError, "Invalid destination memory object");
        return false;
    }

    if(data == NULL) {
        LOG(eError, "Invalid source data");
        return false;
    }

    if((dest_offset + size) > mem->requestedSize) {
        if(size > mem->requestedSize) {
           LOG(eError, "Invalid size %ld (too large)", size);
        } else {
            LOG(eError, "Invalid destination offset %ld (too large)", dest_offset);
        }
        return false;
    }

    if(mem->data != NULL) {
        ::memcpy((uint8_t*)mem->data + dest_offset, (uint8_t*)data + src_offset, size);
        return true;
    }
    else {
        LOG(eError, "Destination memory not allocated");
    }

    return false;
}

void LocalAllocator::logAllocation(void* data, size_t requestedSize)
{
    if (data != NULL) {
        LOG(eTrace, "Allocated memory %ld ptr = %p", requestedSize, data);
    } else {
        LOG(eError, "Failed to allocate memory %ld", requestedSize);
    }
}

gboolean LocalAllocator::wrap(GstRdkMemory* mem, MemHandle handle)
{
    LOG(eError, "Not supported\n");
    return false;
}

gboolean LocalAllocator::get_available_memory(size_t * free_mem)
{
    if (!free_mem)
    {
        LOG(eError, "Missing input parameter\n");
        return false;
    }

    *free_mem = SIZE_MAX;
    return true;
}