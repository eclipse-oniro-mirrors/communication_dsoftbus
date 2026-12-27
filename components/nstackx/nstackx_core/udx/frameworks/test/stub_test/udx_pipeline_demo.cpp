/*
 * Copyright (c) 2024~2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "filter_base.h"
#include "buffer_queue.h"
#include "pipeline.h"
#include <linux/dma-heap.h>

#define BUFFE_SIZE 1024
#define BUFFE_CNT 10

class TestFilter : public UdxFilterBase {
public:
    explicit TestFilter(int32_t channelFd) : UdxFilterBase(channelFd, 1)
    {}

protected:
    int Prepare_()
    {
        // filter has no dev node
        if (IsPureUserMode()) {
            BufferQueueNoifyCbInfo consumerCbInfo;
            BufferQueueNoifyCbInfo producerCbInfo;
            // 设置回调
            GetInputBufferQueue()->SetConsumerNotifyCb(consumerCbInfo);
            GetOutputBufferQueue()->SetProducerNotifyCb(producerCbInfo);
            return 0;
        }
        return 0;
    }
    int Start_()
    {
        return 0;
    }
    int Stop_()
    {
        return 0;
    }
    int Reset_()
    {
        return 0;
    }
    int Pause_()
    {
        return 0;
    }
    int Resume_()
    {
        return 0;
    }
    void OnEvent(int eventType, void *data, size_t dataLen)
    {}
    void OnMessage(int msgType, void *data, size_t dataLen)
    {
        // 内核无法处理的消息在用户态处理
        if (msgType == 0) {
            int32_t bufferFd = ((int32_t *)data)[0];
            int32_t bufferSize = ((int32_t *)data)[1];
            UdxBufferRef bufferRef(bufferFd, bufferSize);
            char *buffer = (char *)bufferRef.Map();
            // process buffer data
            UdxBufferRef outputBufferRef = GetOutputBufferQueue()->GetBufferFromBufferPool();
            // write data
            GetOutputBufferQueue()->ReturnBufferToWorkQueue(outputBufferRef);
        }
    }
};

class DownloadFilterFactory : public UdxFilterFactory {
public:
    const std::string GetSupportFilterType()
    {
        return "UdxUrlDownloader";
    }
    std::shared_ptr<UdxFilterBase> CreateFilter(const std::string &filterTyp)
    {
        return std::make_shared<TestFilter>(GetChannelFd());
    }
};
ADD_FILTER_FACTORY(DownloadFilterFactory)

class DemuxerFilterFactory : public UdxFilterFactory {
public:
    const std::string GetSupportFilterType()
    {
        return "UdxDemuxer";
    }
    std::shared_ptr<UdxFilterBase> CreateFilter(const std::string &filterTyp)
    {
        return std::make_shared<TestFilter>(GetChannelFd());
    }
};
ADD_FILTER_FACTORY(DemuxerFilterFactory)

class VideoDecoderFilterFactory : public UdxFilterFactory {
public:
    const std::string GetSupportFilterType()
    {
        return "UdxVideoDecoder";
    }
    std::shared_ptr<UdxFilterBase> CreateFilter(const std::string &filterTyp)
    {
        return std::make_shared<TestFilter>(GetChannelFd());
    }
};
ADD_FILTER_FACTORY(VideoDecoderFilterFactory)

class AudioDecoderFilterFactory : public UdxFilterFactory {
public:
    const std::string GetSupportFilterType()
    {
        return "UdxAudioDecoder";
    }
    std::shared_ptr<UdxFilterBase> CreateFilter(const std::string &filterTyp)
    {
        return std::make_shared<TestFilter>(GetChannelFd());
    }
};
ADD_FILTER_FACTORY(AudioDecoderFilterFactory)

class VideoSinkFilterFactory : public UdxFilterFactory {
public:
    const std::string GetSupportFilterType()
    {
        return "UdxVideoSink";
    }
    std::shared_ptr<UdxFilterBase> CreateFilter(const std::string &filterTyp)
    {
        return std::make_shared<TestFilter>(GetChannelFd());
    }
};
ADD_FILTER_FACTORY(VideoSinkFilterFactory)

class AudioSinkFilterFactory : public UdxFilterFactory {
public:
    const std::string GetSupportFilterType()
    {
        return "UdxAudioSink";
    }
    std::shared_ptr<UdxFilterBase> CreateFilter(const std::string &filterTyp)
    {
        return std::make_shared<TestFilter>(GetChannelFd());
    }
};
ADD_FILTER_FACTORY(AudioSinkFilterFactory)

void CreatePipeline(UdxPipeline &pipeline)
{
    // create filter
    std::shared_ptr<UdxFilterBase> downloadFilter = pipeline.CreateUdxFilter("UdxUrlDownloader");
    std::shared_ptr<UdxFilterBase> demuxerFilter = pipeline.CreateUdxFilter("UdxDemuxer");
    std::shared_ptr<UdxFilterBase> videoDecoderFilter = pipeline.CreateUdxFilter("UdxVideoDecoder");
    std::shared_ptr<UdxFilterBase> audioDecoderFilter = pipeline.CreateUdxFilter("UdxAudioDecoder");
    std::shared_ptr<UdxFilterBase> videoSinkFilter = pipeline.CreateUdxFilter("UdxVideoSink");
    std::shared_ptr<UdxFilterBase> audioSinkFilter = pipeline.CreateUdxFilter("UdxAudioSink");

    // Alloc Bufferqueue and buffers, then set bufferqueue to filter
    std::unique_ptr<UdxBufferQueue> demuxerInputQueue = UdxBufferQueueManager::AllocUdxBufferQueue(BUFFE_CNT);
    for (int i = 0; i < BUFFE_CNT; i++) {
        demuxerInputQueue->AddBuffer(UdxBufferAllocator::Alloc(BUFFE_SIZE, DMA_HEAP_VALID_HEAP_FLAGS));
    }
    demuxerFilter->SetInputBufferQueue(std::move(demuxerInputQueue));
    std::unique_ptr<UdxBufferQueue> videoDecoderInputQueue = UdxBufferQueueManager::AllocUdxBufferQueue(BUFFE_CNT);
    for (int i = 0; i < BUFFE_CNT; i++) {
        videoDecoderInputQueue->AddBuffer(UdxBufferAllocator::Alloc(BUFFE_SIZE, DMA_HEAP_VALID_HEAP_FLAGS));
    }
    videoDecoderFilter->SetInputBufferQueue(std::move(videoDecoderInputQueue));
    std::unique_ptr<UdxBufferQueue> audioDecoderInputQueue = UdxBufferQueueManager::AllocUdxBufferQueue(BUFFE_CNT);
    for (int i = 0; i < BUFFE_CNT; i++) {
        audioDecoderInputQueue->AddBuffer(UdxBufferAllocator::Alloc(BUFFE_SIZE, DMA_HEAP_VALID_HEAP_FLAGS));
    }
    audioDecoderFilter->SetInputBufferQueue(std::move(audioDecoderInputQueue));
    std::unique_ptr<UdxBufferQueue> videoSinkInputQueue = UdxBufferQueueManager::AllocUdxBufferQueue(BUFFE_CNT);
    for (int i = 0; i < BUFFE_CNT; i++) {
        videoSinkInputQueue->AddBuffer(UdxBufferAllocator::Alloc(BUFFE_SIZE, DMA_HEAP_VALID_HEAP_FLAGS));
    }
    videoSinkFilter->SetInputBufferQueue(std::move(videoSinkInputQueue));
    std::unique_ptr<UdxBufferQueue> audioSinkInputQueue = UdxBufferQueueManager::AllocUdxBufferQueue(BUFFE_CNT);
    for (int i = 0; i < BUFFE_CNT; i++) {
        audioSinkInputQueue->AddBuffer(UdxBufferAllocator::Alloc(BUFFE_SIZE, DMA_HEAP_VALID_HEAP_FLAGS));
    }
    audioSinkFilter->SetInputBufferQueue(std::move(audioSinkInputQueue));

    // Link filter
    downloadFilter->Link(demuxerFilter);
    demuxerFilter->Link(videoDecoderFilter, 0);
    demuxerFilter->Link(audioDecoderFilter, 1);
    videoDecoderFilter->Link(videoSinkFilter);
    audioDecoderFilter->Link(audioSinkFilter);
    pipeline.SetHeadFilter(downloadFilter);
}

int main()
{
    UdxPipeline pipeline;
    CreatePipeline(pipeline);
    pipeline.Prepare();
    pipeline.Start();
    // msg
    pipeline.Stop();
}