#include <iostream>
#include <thread>
#include <cstdlib>
#include <exception>


#include "gst_svp_meta.h"
#include "device/mediatek_helpers.h"
#include "mi_common.h"
#include "mi_video.h"


void sinkContextTest()
{
    std::cout << "Sink test thread running" << std::endl;
    void * sinkContext = nullptr;

    std::cout << "Getting sink context" << std::endl;
    if (!gst_svp_ext_get_context(&sinkContext, VideoSink, 0))
    {
        std::cout << "Failed to create video sink context" << std::endl;
        return;
    }

    std::cout << "Got sink context" << std::endl;

    MI_HANDLE vHandle = MI_HANDLE_NULL;

    if (!gst_svp_ext_context_process_store_get_value(sinkContext, "videoHandle", &vHandle, sizeof(MI_HANDLE)))
    {
        std::cout << "Failed to get videoHandle from sink context" << std::endl;
        return;
    }

    std::cout << "Got video handle " << std::hex << vHandle << std::dec << " from sink context" << std::endl;

    std::cout << "Destroying sink context" << std::endl;

    if (!gst_svp_ext_free_context(sinkContext))
    {
        std::cout << "Failed to free sink context" << std::endl;
        return;
    }

    std::cout << "Destroyed sink context - end of thread" << std::endl;
}

void serverContextTest()
{
    std::cout << "Server test thread running" << std::endl;
    void * serverContext = nullptr;

    std::cout << "Getting server context" << std::endl;
    if (!gst_svp_ext_get_context(&serverContext, Server, 0))
    {
        std::cout << "Failed to create server context" << std::endl;
        return;
    }

    MI_HANDLE vHandle = MI_HANDLE_NULL;

    if (!gst_svp_ext_context_process_store_get_value(serverContext, "videoHandle", &vHandle, sizeof(MI_HANDLE)))
    {
        std::cout << "Failed to get videoHandle from server context" << std::endl;
        return;
    }

    std::cout << "Got video handle " << std::hex << vHandle << std::dec << " from server context" << std::endl;

    MI_HANDLE svpHandle = MI_HANDLE_NULL;

    if (!gst_svp_ext_context_process_store_get_value(serverContext, "svpHandle", &svpHandle, sizeof(MI_HANDLE)))
    {
        std::cout << "Failed to get svpHandle from server context" << std::endl;
        return;
    }

    std::cout << "Got svp handle " << std::hex << svpHandle << std::dec << " from server context" << std::endl;

    std::cout << "Destroying server context" << std::endl;

    if (!gst_svp_ext_free_context(serverContext))
    {
        std::cout << "Failed to free server context" << std::endl;
        return;
    }

    std::cout << "Destroyed server context - end of thread" << std::endl;
}

int main(int argc, char ** argv)
{
    std::cout << "Gst SVP Ext test app" << std::endl;

    std::cout << "Init gstreamer" << std::endl;
    gst_init (&argc, &argv);
    std::cout << "finish init gstreamer" << std::endl;


    // {
    //     std::cout << "Starting test threads" << std::endl;

    //     std::thread sinkThread(sinkContextTest);

    //     usleep(250);

    //     std::thread serverThread(serverContextTest);

    //     std::cout << "Waiting for test threads to complete" << std::endl;

    //     sinkThread.join();

    //     serverThread.join();

    //     std::cout << "Test threads complete - done" << std::endl;
    // }


    // {
    //     std::cout << "re-running tests but init svp first!" << std::endl;

    //     std::cout << "Starting test threads" << std::endl;

    //     std::thread serverThread(serverContextTest);
    //     usleep(250);
    //     std::thread sinkThread(sinkContextTest);


    //     std::cout << "Waiting for test threads to complete" << std::endl;

    //     serverThread.join();
    //     sinkThread.join();

    //     std::cout << "Test threads complete - done" << std::endl;
    // }

    {
        std::cout << "Running cleardata transform test" << std::endl;

        std::cout << "Getting server context" << std::endl;
        void * serverContext = nullptr;
        if (!gst_svp_ext_get_context(&serverContext, Server, 0))
        {
            std::cout << "Failed to create server context" << std::endl;
            return 1;
        }

        // TODO need to start video handle?
        MI_HANDLE hVideo = MI_HANDLE_NULL;
        if (!gst_svp_ext_context_process_store_get_value(serverContext, "videoHandle", (void*)&hVideo, sizeof(MI_HANDLE)))
        {
            std::cout << "Failed to get video handle during cleardata transform test" << std::endl;
            return 1;
        }

        // std::cout << "Allocating token" << std::endl;
        // void * token = nullptr;
        // if (svp_buffer_alloc_token(&token))
        // {
        //     std::cout << "Successfully allocated token" << std::endl;

        //     std::cout << "Freeing token" << std::endl;
        //     if (svp_buffer_free_token(token))
        //     {
        //         std::cout << "Successfully freed token" << std::endl;
        //     }
        //     else
        //     {
        //         std::cout << "Failed to free token!" << std::endl;
        //     }
        // }
        // else
        // {
        //     std::cout << "Failed to allocate token!" << std::endl;
        // }

        std::cout << "Checking for available buffers for video" << std::endl;
        if(!svp_pipeline_buffers_available(serverContext, Video))
        {
            std::cout << "NO buffers available for video" << std::endl;
        }
        else
        {
            std::cout << "buffers available for video" << std::endl;
        }

        std::cout << "Checking for available buffers for audio" << std::endl;
        if(!svp_pipeline_buffers_available(serverContext, Audio))
        {
            std::cout << "NO buffers available for audio" << std::endl;
        }
        else
        {
            std::cout << "buffers available for audio" << std::endl;
        }

        std::cout << "Allocating svp data block" << std::endl;
        void * dataBlock;
        if (!gst_svp_allocate_data_block(serverContext, &dataBlock, 256, 256, true))
        {
            std::cout << "Failed to allocate svp data block" << std::endl;
        }
        else
        {

            std::cout << "Allocated svp data block" << std::endl;
            if (!gst_svp_has_header(serverContext, dataBlock))
            {
                std::cout << "Allocated data block does not have SVP header!" << std::endl;
                throw std::exception();
            }

            std::cout << "Header is present on svp data block" << std::endl;

            TokenType type;
            if (!gst_svp_header_get_field(serverContext, dataBlock, SvpHeaderFieldName::Type, (uint32_t *) &type))
            {
                std::cout << "Failed to get type from svp data block" << std::endl;
                throw std::exception();
            }
            
            std::cout << "got data type " << type << std::endl;

            if (type != TokenType::PreAllocatedHandle)
            {
                std::cout << "Data block does not contain a pre-allocated handle!" << std::endl;
                throw std::exception();
            }

            MI_SVP_SecureHandle_t secureHandle;
            if (!gst_svp_header_get_field(serverContext, dataBlock, SvpHeaderFieldName::OutputBuffer, (uint32_t*) &secureHandle))
            {
                std::cout << "Failed to get output buffer from datablock" << std::endl;
                throw std::exception();
            }

            std::cout << "Retrieved preallocated buffer from svp data block: " << handle_to_string(&secureHandle) << std::endl;

            uint32_t dataSize = 0;
            if (!gst_svp_header_get_field(serverContext, dataBlock, SvpHeaderFieldName::DataSize, &dataSize))
            {
                std::cout << "Failed to get data size from svp data block" << std::endl;
                throw std::exception();
            }

            std::cout << "Retrieve data size of " << dataSize << " from data block" << std::endl;

            std::cout << "Attempting svp buffer append transform" << std::endl;

            GstBuffer* decryptedBuffer = gst_buffer_new_allocate(NULL, 256, NULL);

            if (!decryptedBuffer)
            {
                std::cout << "Failed to allocate gst buffer for append transform test" << std::endl;
                throw std::exception();
            }

            if (!gst_buffer_append_svp_transform(serverContext, decryptedBuffer, nullptr, 0, dataBlock, 256))
            {
                std::cout << "Failed to append decrypted handle to gst buffer" << std::endl;
            }

            std::cout << "Successfully appended decrypted handle to gst buffer" << std::endl;

            gst_buffer_unref(decryptedBuffer);

            std::cout << "Calling free for data block" << std::endl;

            gst_svp_free_data_block(serverContext, dataBlock);

            std::cout << "freed data block" << std::endl;
        }



        std::cout << "Attempting to allocate a GstBuffer" << std::endl;
        GstBuffer * clearDataBuff = gst_buffer_new_allocate(NULL, 256, NULL);
        if (!clearDataBuff)
        {
            std::cout << "Failed to allocate clear data buffer for test" << std::endl;
        }
        else
        {
            std::cout << "Making cleardata transform call" << std::endl;
            if (!gst_buffer_svp_transform_from_cleardata(serverContext, clearDataBuff, Video))
            {
                std::cout << "Failed to transform from clear data" << std::endl;
            }
            else
            {
                std::cout << "Successfully performed clear data transform?" << std::endl;
            }

            std::cout << "Unreffing clear data buffer" << std::endl;
            gst_buffer_unref(clearDataBuff);
        }

        std::cout << "Freeing server context" << std::endl;
        if (!gst_svp_ext_free_context(serverContext))
        {
            std::cout << "Failed to free server context" << std::endl;
        }

        std::cout << "Completed cleardata transform test" << std::endl;
    }

    return 0;
}