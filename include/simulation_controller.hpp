#ifndef SIMULATION_CONTROLLER_HPP
#define SIMULATION_CONTROLLER_HPP

#include <systemc>
using namespace sc_core;

#include "result.h"
#include "request.h"

SC_MODULE(SIMULATION_CONTROLLER) {
    // input ports of the controller (output ports of the cache module)
    sc_in<bool> ready;
    sc_in<bool> miss;
    sc_in<uint32_t> rdata;
    // output ports of the controller (input ports of the cache module)
    sc_out<uint32_t> addr;
    sc_out<uint32_t> wdata;
    sc_out<bool> r;
    sc_out<bool> w;

    // Values for simulation (Requests and result object)
    Result* result;
    Request* requests;
    size_t requests_size;

    // empty default constructor
    SC_CTOR(SIMULATION_CONTROLLER);

    SIMULATION_CONTROLLER(const sc_module_name &name, Result* result, Request* requests, size_t requests_size) : sc_module(name), result(result), requests(requests), requests_size(requests_size) {
        // declares method as SC_THREAD that is sensitive to the cache's ready signal
        SC_THREAD(behaviour);
        sensitive << ready.pos();
    }

    void behaviour() {
        for (size_t i = 0; i < requests_size; i++) {
            // Set signals according to request
            addr.write(requests[i].addr);
            if (requests[i].w) { // write request
                wdata.write(requests[i].data);
                w.write(true);
                r.write(false);
            } else { // read request
                wdata.write(0);
                w.write(false);
                r.write(true);
            }

            // wait for ready signal
            wait();

            // read result signals
            if (miss.read() == 1) { // cache miss
                result->misses++;
            } else { // cache hit
                result->hits++;
            }
            if (!requests[i].w) { // write data to request in case of read request
                requests[i].data = rdata.read();
            }
        }
        // Stop the simulation after the last Request was executed
        sc_stop();
    }
};

#endif // SIMULATION_CONTROLLER_HPP