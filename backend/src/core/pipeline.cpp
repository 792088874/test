#include "pipeline.h"
#include <spdlog/spdlog.h>
#include "../protocol/decoder.h"

DataPipeline::DataPipeline(size_t num_workers)
    : workers_(std::make_unique<ThreadPool>(num_workers))
    , incoming_queue_(2048)
{
}

void DataPipeline::start() {
    running_ = true;
    feeder_thread_ = std::thread(&DataPipeline::feeder_loop, this);
    spdlog::info("DataPipeline started — {} workers", workers_->thread_count());
}

void DataPipeline::stop() {
    running_ = false;
    incoming_queue_.stop();
    workers_->stop();
    if (feeder_thread_.joinable()) feeder_thread_.join();
    spdlog::info("DataPipeline stopped");
}

void DataPipeline::feed_raw(std::vector<uint8_t> data, std::string source_addr) {
    RawPacket raw{std::move(data), std::move(source_addr), std::chrono::steady_clock::now()};
    if (!incoming_queue_.push(std::move(raw))) {
        spdlog::warn("Pipeline: incoming queue full, dropping packet from {}", source_addr);
    }
}

void DataPipeline::feeder_loop() {
    while (running_) {
        auto raw = incoming_queue_.try_pop_for(std::chrono::milliseconds(50));
        if (!raw) continue;

        workers_->enqueue([this, raw = std::move(*raw)]() {
            process_one(std::move(raw));
        });
    }
}

void DataPipeline::process_one(RawPacket raw) {
    // 1) Optional raw callback
    if (raw_cb_) raw_cb_(raw);

    // 2) Parse binary protocol
    auto parsed = ProtocolDecoder::parse(raw);
    if (!parsed.valid) return;

    // 3) Decode into high-level struct
    auto decoded = ProtocolDecoder::decode(parsed);
    if (!decoded.valid) return;

    // 4) Push to WS clients (via callback, runs in this worker thread)
    if (decoded_cb_) {
        decoded_cb_(std::move(decoded));
    }
}
