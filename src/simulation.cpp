#include <systemc>
#include "memory_cache.hpp"
#include "main_memory.hpp"
#include "simulation_controller.hpp"
#include "request.h"
#include "result.h"

extern "C" int run_simulation(Result* result, Request* requests, size_t requests_size, uint32_t cycles, uint8_t num_cache_levels, uint32_t cacheline_size, uint32_t num_lines_l1, uint32_t num_lines_l2, uint32_t num_lines_l3, uint32_t latency_l1, uint32_t latency_l2, uint32_t latency_l3, uint8_t mapping_strategy, const char* tracefile_path, uint8_t detailed);

int run_simulation(Result* result, Request* requests, size_t requests_size, uint32_t cycles, uint8_t num_cache_levels, uint32_t cacheline_size, uint32_t num_lines_l1, uint32_t num_lines_l2, uint32_t num_lines_l3, uint32_t latency_l1, uint32_t latency_l2, uint32_t latency_l3, uint8_t mapping_strategy, const char* tracefile_path, uint8_t detailed) {
    // global clock for SystemC
    sc_clock clk("clk", 1, SC_NS);

    // signals required by the main memory module
    // -> Input Signals
    sc_signal<uint32_t> mem_addr;
    sc_signal<uint32_t> mem_wdata;
    sc_signal<bool> mem_r;
    sc_signal<bool> mem_w;
    sc_signal<uint32_t> mem_rdata;
    sc_signal<bool> mem_ready;

    // signals further required by the memory cache module
    // -> Input Signals
    sc_signal<uint32_t> addr;
    sc_signal<uint32_t> wdata;
    sc_signal<bool> r;
    sc_signal<bool> w;
    // -> Output Signals
    sc_signal<uint32_t> rdata;
    sc_signal<bool> ready;
    sc_signal<bool> miss;

    // initialize SystemC memory cache module
    MEMORY_CACHE memory_cache("memory_cache_module", num_cache_levels, cacheline_size, num_lines_l1, num_lines_l2, num_lines_l3, latency_l1, latency_l2, latency_l3, mapping_strategy, static_cast<bool>(detailed));
    MAIN_MEMORY main_memory("main_memory_module");
    SIMULATION_CONTROLLER simulation_controller("simulation_controller", result, requests, requests_size);

    // connect signals to main memory
    main_memory.clk(clk);
    main_memory.addr(mem_addr);
    main_memory.wdata(mem_wdata);
    main_memory.r(mem_r);
    main_memory.w(mem_w);
    main_memory.rdata(mem_rdata);
    main_memory.ready(mem_ready);

    // connect signals to memory cache
    // -> Memory Signals
    memory_cache.mem_ready(mem_ready);
    memory_cache.mem_rdata(mem_rdata);
    memory_cache.mem_addr(mem_addr);
    memory_cache.mem_wdata(mem_wdata);
    memory_cache.mem_r(mem_r);
    memory_cache.mem_w(mem_w);
    // → Main Signals
    memory_cache.clk(clk);
    memory_cache.addr(addr);
    memory_cache.wdata(wdata);
    memory_cache.r(r);
    memory_cache.w(w);
    memory_cache.rdata(rdata);
    memory_cache.ready(ready);
    memory_cache.miss(miss);

    //connect signals to simulation controller
    simulation_controller.addr(addr);
    simulation_controller.wdata(wdata);
    simulation_controller.r(r);
    simulation_controller.w(w);
    simulation_controller.rdata(rdata);
    simulation_controller.miss(miss);
    simulation_controller.ready(ready);

    // Creating the trace file if specified by the command line prompt

    sc_trace_file* trace_file = nullptr;

    if (tracefile_path != nullptr) {
        trace_file = sc_create_vcd_trace_file(tracefile_path);
        if (trace_file == nullptr) {
            std::cerr << "Error: Trace file couldn't be created. The path which was given: " << tracefile_path << std::endl;
            return 1;
        }
        // Setting the trace time resolution to ns to be more readable with our ticking clock which we measure in ns
        trace_file->set_time_unit(1, SC_PS);

        // Tracing all the important signals
        // Main memory signals (traces)
        sc_trace(trace_file, mem_addr, "mem_addr");
        sc_trace(trace_file, mem_wdata, "mem_wdata");
        sc_trace(trace_file, mem_r, "mem_r");
        sc_trace(trace_file, mem_w, "mem_w");
        sc_trace(trace_file, mem_rdata, "mem_rdata");
        sc_trace(trace_file, mem_ready, "mem_ready");
        // Memory cache signals (traces)
        // Input traces
        sc_trace(trace_file, addr, "addr");
        sc_trace(trace_file, wdata, "wdata");
        sc_trace(trace_file, r, "r");
        sc_trace(trace_file, w, "w");
        // Output traces
        sc_trace(trace_file, rdata, "rdata");
        sc_trace(trace_file, ready, "ready");
        sc_trace(trace_file, miss, "miss");
    }

    // start the simulation for a maximum of cycles, or without limitation
    std::cout << "Starting SystemC simulation..." << std::endl;
    if (cycles == 0) {
        sc_start();
    } else {
        sc_start(static_cast<double>(cycles), SC_NS);
    }
    std::cout << "SystemC Simulation ended." << std::endl;

    // read actual cycles the simulation used
    result->cycles = static_cast<uint32_t>(sc_time_stamp().to_double());

    // Close the trace file if there was any
    if (trace_file != nullptr) {
        sc_close_vcd_trace_file(trace_file);
    }

    return 0;
}

// default sc_main implementation, as discussed in the tutorials
int sc_main(int argc, char* argv[]) {
    std::cout << "ERROR" << std::endl;
    return 1;
}