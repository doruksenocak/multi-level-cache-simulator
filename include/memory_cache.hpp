#ifndef MEMORY_CACHE_HPP
#define MEMORY_CACHE_HPP

#include <systemc>
#include <systemc.h>
using namespace sc_core;

// include Modules for different Cache Levels
#include "memory_cache_LX.hpp"

SC_MODULE(MEMORY_CACHE) {
    // Input-Ports of the module
    sc_in<bool> clk;
    sc_in<uint32_t> addr;
    sc_in<uint32_t> wdata;
    sc_in<bool> r;
    sc_in<bool> w;

    sc_in<bool> mem_ready;
    sc_in<uint32_t> mem_rdata;

    // Output-Ports of the module
    sc_out<uint32_t> rdata;
    sc_out<bool> ready;
    sc_out<bool> miss;

    sc_out<uint32_t> mem_addr;
    sc_out<uint32_t> mem_wdata;
    sc_out<bool> mem_r;
    sc_out<bool> mem_w;

    // Modules for Cache Levels L1-L3
    uint8_t cache_levels;
    MEMORY_CACHE_LX l1_cache_module;
    MEMORY_CACHE_LX l2_cache_module;
    MEMORY_CACHE_LX l3_cache_module;
    std::vector<MEMORY_CACHE_LX*> level_modules;

    // signals for cache levels 1-3 - for a detailed explanation see the header file for the cache levels
    sc_vector<sc_signal<bool>> enable_signals;
    sc_vector<sc_signal<uint32_t>> addr_signals;
    sc_vector<sc_signal<uint32_t>> wdata_signals;
    sc_vector<sc_signal<bool>> r_signals;
    sc_vector<sc_signal<bool>> w_signals;
    sc_vector<sc_signal<bool>> get_ready_signals;
    sc_vector<sc_signal<uint32_t>> get_rdata_signals;
    sc_vector<sc_signal<uint32_t>> rdata_signals;
    sc_vector<sc_signal<bool>> ready_signals;
    sc_vector<sc_signal<bool>> miss_signals;
    sc_vector<sc_signal<bool>> getRequest_signals;
    
    // latency configuration of the different cache levels
    uint32_t latency_l1;
    uint32_t latency_l2;
    uint32_t latency_l3;

    // whether we want to show detailed read and write output
    bool detailed;

    // empty default constructor, 
    SC_CTOR(MEMORY_CACHE);

    // Constructor, with parameters that specify the cache
    MEMORY_CACHE(const sc_module_name &name, const uint8_t num_cache_levels, const uint32_t cacheline_size, const uint32_t num_lines_l1, const uint32_t num_lines_l2, const uint32_t num_lines_l3, const uint32_t latency_l1, const uint32_t latency_l2, const uint32_t latency_l3, const uint8_t mapping_strategy, const bool detailed) : sc_module(name), cache_levels(num_cache_levels), l1_cache_module("L1", cacheline_size, num_lines_l1, mapping_strategy), l2_cache_module("L2", cacheline_size, num_lines_l2, mapping_strategy), l3_cache_module("L3", cacheline_size, num_lines_l3, mapping_strategy), enable_signals("enable_signals", 3),
        //initialize cache modules
        addr_signals("addr_signals", 3),
        wdata_signals("wdata_signals", 3),
        r_signals("r_signals", 3),
        //initialize signal vectors
        w_signals("w_signals", 3),
        get_ready_signals("get_ready_signals", 3),
        get_rdata_signals("get_rdata_signals", 3),
        rdata_signals("rdata_signals", 3),
        ready_signals("ready_signals", 3),
        miss_signals("miss_signals", 3),
        getRequest_signals("getRequest_signals", 3),
        latency_l1(latency_l1),
        latency_l2(latency_l2),
        latency_l3(latency_l3),
        detailed(detailed) {

            // insert cache modules into vector for easier access
            level_modules.push_back(&l1_cache_module);
            level_modules.push_back(&l2_cache_module);
            level_modules.push_back(&l3_cache_module);

            // initialize thread for the module, sensitive to the main clock
            SC_THREAD(behaviour);
            sensitive << clk.pos();

            // Connect the Cache Levels to the signals
            for (int i = 0; i < 3; i++) {
                level_modules[i]->clk(clk);
                level_modules[i]->enable(enable_signals[i]);
                level_modules[i]->addr(addr_signals[i]);
                level_modules[i]->wdata(wdata_signals[i]);
                level_modules[i]->r(r_signals[i]);
                level_modules[i]->w(w_signals[i]);
                level_modules[i]->get_ready(get_ready_signals[i]);
                level_modules[i]->get_rdata(get_rdata_signals[i]);
                level_modules[i]->rdata(rdata_signals[i]);
                level_modules[i]->ready(ready_signals[i]);
                level_modules[i]->miss(miss_signals[i]);
                level_modules[i]->getRequest(getRequest_signals[i]);
            }
        }

    // return content in cacheline, returned by the module for the given cache level
    uint8_t getCacheLineContent(uint32_t level, uint32_t lineIndex, uint32_t index) const {
        if (level < 1 || level > cache_levels) {
            throw std::out_of_range("arguments are invalid!");
        }
        return level_modules[level - 1]->getCacheLineContent(lineIndex, index);
    }

    int read(int level) {
        // write data necessary for read request to cache level module and enable it
        enable_signals[level].write(true);
        addr_signals[level].write(addr.read());
        r_signals[level].write(true);
        // wait for it to start and then disable to keep it from restarting
        wait();
        enable_signals[level].write(false);
        // wait for retrieve request or ready signal
        while (getRequest_signals[level].read() != 1 && ready_signals[level].read() != 1) {
            wait();
        }
        if (getRequest_signals[level].read()) {
            return 1; // value requested
        } else {
            return 0; // value was already cached
        }
    } 

    void write() {
        // set signals for writing to each cache level
        for (int i = 0; i < cache_levels; i++) {
            w_signals[i].write(true);
            enable_signals[i].write(true);
            addr_signals[i].write(addr.read());
            wdata_signals[i].write(wdata.read());
        }

        // write back to memory as well
        mem_addr.write(addr.read());
        mem_wdata.write(wdata.read());
        mem_w.write(true);
        wait();

        // tell cache levels to not start again
        for (int i = 0; i < cache_levels; i++) {
            enable_signals[i].write(false);
        }

        // reset memory write
        mem_w.write(false);

        // update cache levels and make sure that cache is done writing (even though it should be faster in theory)
        // return miss if value was not stored anywhere
        bool miss_val = true;
        for (int i = 0; i < cache_levels; i++) {
            while (!ready_signals[i].read()) {
                wait();
            }
            miss_val = miss_val && miss_signals[i].read();
        }
        miss.write(miss_val);

        // wait for memory to finish writing
        do {
            wait();
        } while (mem_ready.read() != 1);
    }

    void retrieve_from_memory() {
        // all available cache levels produced a cache miss, now we need to retrieve the data from the main memory
        mem_addr.write(addr.read());
        mem_r.write(true);
        // reset memory so it doesn't read again
        wait();
        mem_r.write(false);
        do {
            wait(); // wait for memory to finish reading
        } while (mem_ready.read() != 1);

        // cache the value we got from memory
        for (int i = 0; i < cache_levels; i++) {
            get_rdata_signals[i].write(mem_rdata.read());
            get_ready_signals[i].write(true);
        }

        // return
        rdata.write(mem_rdata.read());
        miss.write(true);

        // wait for caches to cache the data
        for (int i = 0; i < cache_levels; i++) {
            while (!ready_signals[i].read()) {
                wait();
            }
        }
    }

    void behaviour() {
        while (true) {
            reset_signals();
            if (r.read() && !w.read()) { // Cache in read-mode
                if (read(0)) {
                    // only read from cache level 2 if it exists
                    if (cache_levels > 1) {
                        if (read(1)) {
                            // only read from cache level 3 if it exists
                            if (cache_levels > 2) {
                                if (read(2)) {
                                    // l1, l2 and l3 produced a cache miss, retrieve from memory and return the value
                                    retrieve_from_memory();
                                } else {
                                    // found in l3, now we cache it in l1 and l2
                                    get_rdata_signals[0].write(rdata_signals[2].read());
                                    get_ready_signals[0].write(true);
                                    get_rdata_signals[1].write(rdata_signals[2].read());
                                    get_ready_signals[1].write(true);
                                    // and return it
                                    rdata.write(rdata_signals[2].read());
                                    miss.write(false);
                                    //simulate latency for l3
                                    for (int i = 0; i < latency_l3; i++) {
                                        wait();
                                    }
                                }
                            } else {
                                // only two cache levels
                                // l1 and l2 produced a cache miss, retrieve from memory and return the value
                                retrieve_from_memory();
                            }
                        } else {
                            // found in l2, now we cache it in l1
                            get_rdata_signals[0].write(rdata_signals[1].read());
                            get_ready_signals[0].write(true);
                            // and return it
                            rdata.write(rdata_signals[1].read());
                            miss.write(false);
                            //simulate latency for l2
                            for (int i = 0; i < latency_l2; i++) {
                                wait();
                            }
                        }
                    } else {
                        // only one cache level
                        // l1 produced a cache miss, retrieve from memory and return the value
                        retrieve_from_memory();
                    }
                } else {
                    // found in l1
                    rdata.write(rdata_signals[0].read());
                    miss.write(false);
                    //simulate latency for l1
                    for (int i = 0; i < latency_l1; i++) {
                        wait();
                    }
                }
                //cache ready
                ready.write(true);
                if (detailed) {
                    std::cout << "completed read request at " << addr.read() << std::endl;
                }
            } else if (w.read() && !r.read()) { // Cache in write-mode
                write();
                //cache ready
                ready.write(true);
                if (detailed) {
                    std::cout << "completed write request at " << addr.read() << std::endl;
                }
            }
            wait();
        }
    }

    // reset the sc_in inputs in the memory_cache_LX.hpp in the respective cache level
    // reset the sc_in inputs in the main memory
    // reset the sc_out outputs of the memory cache
    void reset_signals() {
        // Reset internal cache level signals
        for (int i = 0; i < cache_levels; i++) {
            enable_signals[i].write(false);
            addr_signals[i].write(0);
            wdata_signals[i].write(0);
            r_signals[i].write(false);
            w_signals[i].write(false);
            get_ready_signals[i].write(false);
            get_rdata_signals[i].write(0);
        }

        // Reset outputs of MEMORY_CACHE (this module)
        rdata.write(0);
        ready.write(false);
        miss.write(false);

        // Reset main memory inputs via sc_outs
        mem_addr.write(0);
        mem_wdata.write(0);
        mem_r.write(false);
        mem_w.write(false);
    }

};

#endif // MEMORY_CACHE_HPP