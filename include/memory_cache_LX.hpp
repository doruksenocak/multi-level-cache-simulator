#ifndef MEMORY_CACHE_LX_HPP
#define MEMORY_CACHE_LX_HPP

#include <stdint.h>
#include <systemc>
using namespace sc_core;

SC_MODULE(MEMORY_CACHE_LX) {
    // Input Ports of the Cache Level
    sc_in<bool> clk;
    sc_in<bool> enable;
    sc_in<uint32_t> addr;
    sc_in<uint32_t> wdata;
    sc_in<bool> r;
    sc_in<bool> w;
    sc_in<bool> get_ready; // 1 if the controller has responded to the get data request for the data not in the cache
    sc_in<uint32_t> get_rdata; // -> the actual data

    // Output ports of the Cache Level
    sc_out<uint32_t> rdata;
    sc_out<bool> ready;
    sc_out<bool> miss;
    sc_out<bool> getRequest; // 1 if data is requested from controller

    // Information for each cache line
    struct CacheLine {
        uint32_t addr_tag;
        uint32_t lru_index;
        std::vector<uint8_t> data; // contains the actual data for each byte
        std::vector<bool> cached; // contains the information about the cache status of each byte (1: cached, 0: not cached)
    };

    // Cache-Array consisting of cache lines
    std::vector<CacheLine> cache;

    // Configuration
    uint8_t mapping_strategy;
    uint32_t num_cacheLines;
    uint32_t cacheline_size;
    uint32_t lru_index_next;

    // for calculating the index and offset of an address
    uint8_t indexbits;
    uint8_t offsetbits;

    // empty default constructor
    SC_CTOR(MEMORY_CACHE_LX);

    MEMORY_CACHE_LX(const sc_module_name &name, uint32_t cacheline_size, uint32_t num_lines, uint8_t mapping_strategy) : sc_module(name), mapping_strategy(mapping_strategy), num_cacheLines(num_lines), cacheline_size(cacheline_size), lru_index_next(1) {
        // initialize cache with number of lines and bytes for each cache line
        cache.resize(num_cacheLines);
        for (int i = 0; i < num_lines; i++) {
            CacheLine& c = cache[i];
            c.data.resize(cacheline_size);
            c.cached.resize(cacheline_size);
        }
        // calculate index and offset bits
        indexbits = static_cast<int>(std::log(num_lines) / std::log(2));
        offsetbits = static_cast<int>(std::log(cacheline_size) / std::log(2));
        //defines SC_THREAD method and makes it react to positive clock ticks
        SC_THREAD(behaviour);
        sensitive << clk.pos();
    }

    // return content in cacheline requested by main module
    uint8_t getCacheLineContent(uint32_t lineIndex, uint32_t index) const {
        if (lineIndex > num_cacheLines || index > cacheline_size) {
            throw std::out_of_range("arguments are invalid!");
        } else {
            return cache[lineIndex].data[index];
        }
    }

    void read_direct_mapped() {
        uint32_t address = addr.read();
        // retrieve Element at location where addr would get cached
        uint32_t index = (address >> offsetbits) & ((1 << indexbits) - 1);
        uint32_t offset = address & ((1 << offsetbits) - 1);
        CacheLine& c = cache[index];
        //check if data at address is cached
        if (c.addr_tag == (address >> (offsetbits + indexbits))) {
            // stores return data and current byte
            uint32_t ret = 0;
            int pos = 0;
            // stores whether the retrieved bytes are a hit so far
            bool hit = true;
            // see if data at main cacheline exists and retrieve
            for (int i = offset; i < cacheline_size && pos < 4; i++) {
                if (c.cached[i] == 0) {
                    // data is not cached
                    hit = false;
                    break;
                }
                ret += c.data[i] << (8 * pos);
                pos++;
            }
            // check if data at other cacheline needs to be retrieved
            if (pos < 4 && hit) {
                // trying to read outside allowed adresses
                if (address > 0xFFFFFFFC) {
                    throw std::out_of_range("Trying to read from invalid cache line!");
                }
                CacheLine& cn = cache[(index + 1) % num_cacheLines];
                // check if other cacheline contains correct tag
                if (cn.addr_tag != ((address + pos) >> (offsetbits + indexbits))) {
                    hit = false;
                }
                // retrieve reamaining data
                for (int i = 0; pos < 4 && hit; i++) {
                    if (cn.cached[i] == 0) {
                        // data is not cached
                        hit = false;
                        break;
                    }
                    ret += cn.data[i] << (8 * pos);
                    pos++;
                }
            }
            if (hit) {
                // cache hit - write results
                rdata.write(ret);
                miss.write(false);
                ready.write(true);
                return;
            }
        }
        // cache miss
        // ask cache controller to get data
        getRequest.write(true);

        // wait until controller is done reading
        while (!get_ready.read()) {
            wait();
        }

        // read data from main module
        uint32_t readData = get_rdata.read();
        getRequest.write(false);

        // only reset cache line if tag is different
        if (c.addr_tag != (address >> (offsetbits + indexbits))) {
            // update cache line tag
            c.addr_tag = (address >> (offsetbits + indexbits));
            // reset cache line values
            for (int i = 0; i < cacheline_size; i++) {
                c.data[i] = 0;
                c.cached[i] = false;
            }
        }
        // reset next cacheline as well if needed
        if (cacheline_size < offset + 4) {
            CacheLine& cn = cache[(index + 1) % num_cacheLines];
            if (cn.addr_tag != ((address + 4) >> (offsetbits + indexbits))) {
                // update cache line tag
                cn.addr_tag = ((address + 4) >> (offsetbits + indexbits));
                // reset cache line values
                for (int i = 0; i < cacheline_size; i++) {
                    cn.data[i] = 0;
                    cn.cached[i] = false;
                }
            }
        }
        // cache data from main module
        int pos = 0;
        // cache at main position in cache
        for (int i = offset; i < cacheline_size && pos < 4; i++) {
            c.cached[i] = true;
            c.data[i] = (readData >> (pos * 8));
            pos++;
        }
        // cache at second position as well if needed
        if (pos < 4) {
            CacheLine& cn = cache[(index + 1) % num_cacheLines];
            for (int i = 0; pos < 4; i++) {
                c.cached[i] = true;
                c.data[i] = (readData >> (pos * 8));
                pos++;
            }
        }

        // update signals
        miss.write(true);
        ready.write(true);
    }

    void read_fully_associative() {
        uint32_t address = addr.read();
        uint32_t tag = address >> offsetbits;
        uint32_t offset = address & ((1 << offsetbits) - 1);
        // check if the offset would read outside the cacheline
        bool overflow = offset > (cacheline_size - 4);
        if (address > 0xFFFFFFFC) {
            throw std::out_of_range("Trying to read from invalid cache line!");
        }
        // search for tag in cache
        // position
        int frst = 0;
        int scnd = 0;
        // exist but don't have the right value
        bool exists = false;
        bool exists2nd = false;
        // exists and have the right value
        bool right = false;
        bool right2nd = false;
        // return value for calculation
        uint32_t ret = 0;
        for (int i = 0; i < num_cacheLines; i++) {
            if (overflow && cache[i].addr_tag == tag + 1) {
                CacheLine& c = cache[i];
                scnd = i;
                right2nd = true;
                exists2nd = true;
                // check if the bytes we search for are chached
                for(int i = 0; i < 4 - (cacheline_size - offset); i++) {
                    if (!c.cached[i]) {
                        // cacheline has the right tag, but the data isn't cached, so we have to request the data from the main module
                        right2nd = false;
                        break;
                    }
                    ret += c.data[i] << 8 * ((cacheline_size - offset) + i);
                }
                // Update LRU of current cache line - decrease if necessary
                if (lru_index_next == UINT32_MAX) {
                    decrease_LRU_indices();
                }
                c.lru_index = lru_index_next;
                lru_index_next++;
                // no need to search further
                if (exists) {
                    break;
                }
            }
            if (cache[i].addr_tag == tag) {
                CacheLine& c = cache[i];
                frst = i;
                right = true;
                exists = true;
                // check if the bytes we search for are chached
                for(int i = offset; i < cacheline_size && i < offset + 4; i++) {
                    if (!c.cached[i]) {
                        // cacheline has the right tag, but the data isn't cached, so we have to request the data from the main module
                        right = false;
                        break;
                    }
                    ret += c.data[i] << 8 * (i - offset);
                }
                // Update LRU of current cache line - decrease if necessary
                if (lru_index_next == UINT32_MAX) {
                    decrease_LRU_indices();
                }
                c.lru_index = lru_index_next;
                lru_index_next++;
                // no need to search further
                if (!overflow || (overflow && exists2nd)) {
                    break;
                }
            }
        }

        // if all bytes were cached, return the value
        if ((!overflow && right) || (overflow && right && right2nd)) {
            rdata.write(ret);
            miss.write(false);
            ready.write(true);
            return;
        }

        // ask cache controller to get data
        getRequest.write(true);

        // wait until controller is done reading
        while (!get_ready.read()) {
            wait();
        }

        // data request is done, get the data
        uint32_t readData = get_rdata.read();
        getRequest.write(false);

        // cache values returned from memory
        // update first cacheline
        if (exists) {
            CacheLine& c = cache[frst];
            // cache data returned by controller
            for (int i = offset; i < cacheline_size && i < offset + 4; i++) {
                c.cached[i] = true;
                c.data[i] = (readData >> ((i - offset) * 8));
            }
        } else {
            int least_used_element = 0;
            // tag not found in cache - insert at least used index
            // -> find least used cache line
            int least_used_index = cache[0].lru_index;
            for (int i = 1; least_used_index != 0 && i < num_cacheLines; i++) {
                if (cache[i].lru_index < least_used_index) {
                    least_used_index = cache[i].lru_index;
                    least_used_element = i;
                }
            }

            CacheLine& c = cache[least_used_element];

            // update cache line tag
            c.addr_tag = tag;
            // reset cache line
            for (int i = 0; i < cacheline_size; i++) {
                c.data[i] = 0;
                c.cached[i] = false;
            }

            if (lru_index_next == UINT32_MAX) {
                decrease_LRU_indices(); // decrease to prevent overflow
            }
            // update lru index of cacheline
            c.lru_index = lru_index_next;
            lru_index_next++;

            // cache data returned by controller
            for (int i = offset; i < cacheline_size && i < offset + 4; i++) {
                c.cached[i] = true;
                c.data[i] = (readData >> ((i - offset) * 8));
            }
        }
        // update second cacheline if overflow is set
        if (exists2nd) {
            CacheLine& c = cache[scnd];
            // cache data returned by controller
            for (int i = 0; i < 4 - (cacheline_size - offset); i++) {
                c.cached[i] = true;
                c.data[i] = (readData >> ((cacheline_size - offset) + i) * 8);
            }
        } else if (overflow) {
            int least_used_element = 0;
            // tag not found in cache - insert at least used index
            // -> find least used cache line
            int least_used_index = cache[0].lru_index;
            for (int i = 1; least_used_index != 0 && i < num_cacheLines; i++) {
                if (cache[i].lru_index < least_used_index) {
                    least_used_index = cache[i].lru_index;
                    least_used_element = i;
                }
            }

            CacheLine& c = cache[least_used_element];

            // update cache line tag
            c.addr_tag = tag + 1;
            // reset cache line
            for (int i = 0; i < cacheline_size; i++) {
                c.data[i] = 0;
                c.cached[i] = false;
            }

            if (lru_index_next == UINT32_MAX) {
                decrease_LRU_indices(); // decrease to prevent overflow
            }
            // update lru index of cacheline
            c.lru_index = lru_index_next;
            lru_index_next++;

            // cache data returned by controller
            for (int i = 0; i < 4 - (cacheline_size - offset); i++) {
                c.cached[i] = true;
                c.data[i] = (readData >> ((cacheline_size - offset) + i) * 8);
            }
        }
        
        // update signals
        miss.write(true);
        ready.write(true);
    }

    void write_fully_associative() {
        const uint32_t address = addr.read();
        uint32_t writeData = wdata.read();
        uint32_t tag = address >> offsetbits;
        uint32_t offset = address & ((1 << offsetbits) - 1);
        // check if the offset would write outside the cacheline
        bool overflow = offset > (cacheline_size - 4);
        if (address > 0xFFFFFFFC) {
            throw std::out_of_range("Trying to write to invalid cache line!");
        }
        // search for tag in cache
        // existence of cachelines
        int exists = false;
        int exists2nd = false;
        //search for tag in cache
        bool missret = false;
        for (int i = 0; i < num_cacheLines; i++) {
            if (overflow && cache[i].addr_tag == tag + 1) {
                CacheLine& c = cache[i];
                exists2nd = true;
                // check if the bytes we search for are chached
                for(int i = 0; i < 4 - (cacheline_size - offset); i++) {
                    if (!c.cached[i]) {
                        // cacheline has the right tag, but the data isn't cached
                        missret = true;
                    }
                    c.cached[i] = true;
                    c.data[i] = writeData >> (8 * ((cacheline_size - offset) + i));
                }
                // Update LRU of current cache line - decrease if necessary
                if (lru_index_next == UINT32_MAX) {
                    decrease_LRU_indices();
                }
                c.lru_index = lru_index_next;
                lru_index_next++;

                // no need to search further
                if (exists) {
                    miss.write(missret);
                    ready.write(true);
                    return;
                }
            }
            if (cache[i].addr_tag == tag) {
                CacheLine& c = cache[i];
                exists = true;
                // check if data has already been cached before and update cache miss accordingly and write to cache
                for (int i = offset; i < cacheline_size && i < offset + 4; i++) {
                    if (!c.cached[i]) {
                        // cacheline has the right tag, but the data isn't cached
                        missret = true;
                    }
                    c.cached[i] = true;
                    c.data[i] = writeData >> (8 * (i - offset));
                }
                // Update LRU of current cache - decrease if necessary
                if (lru_index_next == UINT32_MAX) {
                    decrease_LRU_indices();
                }
                c.lru_index = lru_index_next;
                lru_index_next++;

                // no need to search further
                if ((overflow && exists2nd) || !overflow) {
                    miss.write(missret);
                    ready.write(true);
                    return;
                }
            }
        }

        // cache data in main cacheline
        if (!exists) {
            // tag not found in cache - insert at least used index
            // -> find least used cache line
            int least_used_element = 0;
            int least_used_index = cache[0].lru_index;
            for (int i = 1;least_used_index != 0 && i < num_cacheLines; i++) {
                if (cache[i].lru_index < least_used_index) {
                    least_used_index = cache[i].lru_index;
                    least_used_element = i;
                }
            }
            // retrieve cacheline for least recently used element
            CacheLine& c = cache[least_used_element];

            // update cache line tag and lru_index
            c.addr_tag = tag;
            if (lru_index_next == UINT32_MAX) {
                decrease_LRU_indices(); // decrease to prevent overflow
            }
            c.lru_index = lru_index_next;
            lru_index_next++;

            // reset cache line
            for (int i = 0; i < cacheline_size; i++) {
                c.data[i] = 0;
                c.cached[i] = false;
            }

            // write data to cacheline
            for (int i = offset; i < cacheline_size && i < offset + 4; i++) {
                c.cached[i] = true;
                c.data[i] = writeData >> (8 * (i - offset));
            }
        }

        // cache data in second cacheline if necessary
        if (overflow && !exists2nd) {
            // tag not found in cache - insert at least used index
            // -> find least used cache line
            int least_used_element = 0;
            int least_used_index = cache[0].lru_index;
            for (int i = 1;least_used_index != 0 && i < num_cacheLines; i++) {
                if (cache[i].lru_index < least_used_index) {
                    least_used_index = cache[i].lru_index;
                    least_used_element = i;
                }
            }
            // retrieve cacheline for least recently used element
            CacheLine& c = cache[least_used_element];

            // update cache line tag and lru_index
            c.addr_tag = tag + 1;
            if (lru_index_next == UINT32_MAX) {
                decrease_LRU_indices(); // decrease to prevent overflow
            }
            c.lru_index = lru_index_next;
            lru_index_next++;

            // reset cache line
            for (int i = 0; i < cacheline_size; i++) {
                c.data[i] = 0;
                c.cached[i] = false;
            }

            // update cache line
            for(int i = 0; i < 4 - (cacheline_size - offset); i++) {
                c.cached[i] = true;
                c.data[i] = writeData >> (8 * ((cacheline_size - offset) + i));
            }
        }

        // update signals
        miss.write(true);
        ready.write(true);
    }

    void write_direct_mapped() {
        uint32_t address = addr.read();
        uint32_t writeData = wdata.read();
        // retrieve Element at location where addr would get cached
        uint32_t index = (address >> offsetbits) & ((1 << indexbits) - 1);
        uint32_t offset = address & ((1 << offsetbits) - 1);
        CacheLine& c = cache[index];
        // pos in the data to be written
        int pos = 0;
        // miss if data isn't cached already
        bool missret = false;
        // check if data at addr (first cacheline) is cached; if yes, retrieve
        if (c.addr_tag == (address >> (offsetbits + indexbits))) {
            for (int i = offset; i < cacheline_size && pos < 4; i++) {
                if (c.cached[i] == 0) {
                    // data not cached, miss
                    missret = true;
                }
                // update cache
                c.cached[i] = true;
                c.data[i] = (writeData >> (pos * 8));
                pos++;
            }
        } else { // cache miss in first cacheline
            // update cache line tag
            c.addr_tag = (address >> (offsetbits + indexbits));
            // reset cache line
            for (int i = 0; i < cacheline_size; i++) {
                c.data[i] = 0;
                c.cached[i] = false;
            }
            // cache data
            for (int i = offset; i < cacheline_size && pos < 4; i++) {
                c.cached[i] = true;
                c.data[i] = (writeData >> (pos * 8));
                pos++;
            }
            // update miss
            missret = true;
        }
        // check if data at second cacheline needs to be retreived; if yes, retrieve
        if (pos < 4) {
            // trying to read outside allowed adresses
            if (address > 0xFFFFFFFC) {
                throw std::out_of_range("Trying to write to invalid cache line!");
            }
            // check if other cacheline contains correct tag
            CacheLine& cn = cache[(index + 1) % num_cacheLines];
            if (cn.addr_tag == ((address + pos) >> (offsetbits + indexbits))) {
                for (int i = 0; pos < 4; i++) {
                    if (cn.cached[i] == 0) {
                        // data not cached, miss
                        missret = true;
                    }
                    // update cache
                    cn.cached[i] = true;
                    cn.data[i] = (writeData >> (pos * 8));
                    pos++;
                }
            } else {
                // update cache line tag
                cn.addr_tag = ((address + pos) >> (offsetbits + indexbits));
                // reset cache line
                for (int i = 0; i < cacheline_size; i++) {
                    cn.data[i] = 0;
                    cn.cached[i] = false;
                }
                // cache data
                for (int i = 0; pos < 4; i++) {
                    cn.cached[i] = true;
                    cn.data[i] = (writeData >> (pos * 8));
                    pos++;
                }
                // update miss
                missret = true;
            }
        }

        // update signals
        miss.write(missret);
        ready.write(true);
    }

    // used to prevent overflow for the LRU index variable
    void decrease_LRU_indices() {
        uint32_t currentIndex = 1; // value for the next replacement
        // decrease all indices
        for (int i = 0; i < num_cacheLines; i++) {
            uint32_t smallestIndex = UINT32_MAX; // the smallest index available, that isn't smaller or equal to the next index that will be set
            uint32_t smallestIndexAt = UINT32_MAX; // where the smallest index is located in the cache
            // get the smallest index that hasn't been decreased yet
            for (int j = 0; j < num_cacheLines; j++) {
                if (smallestIndex > cache[j].lru_index && cache[j].lru_index > currentIndex) {
                    smallestIndex = cache[j].lru_index;
                    smallestIndexAt = j;
                }
            }
            // if an index that hasn't been decreased is found, decrease it
            if (smallestIndex != UINT32_MAX) {
                cache[smallestIndexAt].lru_index = currentIndex;
                currentIndex++;
            } else {
                break; //no more indices to decrease
            }
        }
        lru_index_next = currentIndex;
    }

    void behaviour() {
        while (true) {
            // reset output when starting new cycle
            miss.write(false);
            ready.write(false);
            rdata.write(0);
            getRequest.write(false);
            

            // wait until the cache level is enabled
            while (!enable.read()) {
                wait();
            }

            // start reading / writing, if the correct signals are set
            if (r.read() && !w.read()) {
                if (mapping_strategy == 0) { // read from direct mapped cache
                    read_direct_mapped();
                } else { // read from fully associative cache
                    read_fully_associative();
                }
            } else if (w.read() && !r.read()) {
                if (mapping_strategy == 0) { // write to direct mapped cache
                    write_direct_mapped();
                } else { // write to fully associative cache
                    write_fully_associative();
                }
            }
            // wait for the controller to retrieve the data from cache
            wait();
        }
    }
};
#endif // MEMORY_CACHE_LX_HPP