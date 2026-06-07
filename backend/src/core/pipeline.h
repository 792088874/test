#pragma once
#include <memory>
#include <functional>
#include <vector>
#include <atomic>
#include <thread>
#include "data_queue.h"
#include "thread_pool.h"
#include "../protocol/protocol_def.h"

class DataPipeline {
public:
    explicit DataPipeline(size_t num_workers);

    void start();
    void stop();

    // Feed raw data into the pipeline from any thread
    void feed_raw(std::vector<uint8_t> data, std::string source_addr);

    // Register callbacks (called from worker threads — keep fast)
    using DecodedCallback = std::function<void(const DecodedPacket&)>;
    using RawCallback = std::function<void(const RawPacket&)>;

    void on_decoded(DecodedCallback cb) { decoded_cb_ = std::move(cb); }
    void on_raw(RawCallback cb) { raw_cb_ = std::move(cb); }

private:
    // Runs in thread pool: parse raw → decode → callback
    void process_one(RawPacket raw);

    std::unique_ptr<ThreadPool> workers_;

    // Incoming raw data queue (producer: UDP thread, consumer: worker thread)
    DataQueue<RawPacket> incoming_queue_;

    DecodedCallback decoded_cb_;
    RawCallback raw_cb_;

    std::atomic<bool> running_{false};
    std::thread feeder_thread_;

    // Feeder: pulls from incoming_queue_, dispatches to thread pool
    void feeder_loop();
};
