//
// Created by Doruk Senocak on 30.06.2025.
//

#include <stdio.h>
#include <stdlib.h>
#include <getopt.h>
#include "request.h"
#include <limits.h>
#include <errno.h>
#include "result.h"

extern int run_simulation(Result* result, Request* requests, size_t requests_size, uint32_t cycles, uint8_t num_cache_levels, uint32_t cacheline_size, uint32_t num_lines_l1, uint32_t num_lines_l2, uint32_t num_lines_l3, uint32_t latency_l1, uint32_t latency_l2, uint32_t latency_l3, uint8_t mapping_strategy, const char* tracefile_path, uint8_t detailed);

// Declare parser so the compiler knows it's implemented elsewhere
int parse_csv_request_file(const char* file_name, Request* requests, size_t* count, size_t max_requests);

int main(int argc, char** argv) {
    printf("Hello everyone!\n");
    printf("This is the main entry gate of our program...\n");

    // Optional arguments (not required)
    uint32_t cycles = 0;
    uint8_t giveDetailedOutput = 0;
    // We declare them as constants because we want to prevent the content of the files from being overwritten.
    // The pointer might point to some another string but the values cannot be changed
    const char* trace_file = NULL;

    // Positional argument (required)
    const char* input_file = NULL;

    // all the additional optional arguments for the main cache module in SystemC
    // These are the default values if not specified by the user (CLI Prompts)
    uint8_t num_cache_levels = 3;
    uint32_t cacheline_size = 64;
    uint32_t num_lines_l1 = 64;
    uint32_t num_lines_l2 = 128;
    uint32_t num_lines_l3 = 256;
    uint32_t latency_cache_l1 = 4;
    uint32_t latency_cache_l2 = 10;
    uint32_t latency_cache_l3 = 20;
    uint8_t mapping_strategy = 0;
    size_t max_requests = 1024;

    // option is a predefined struct coming from getopt.h.
    // getopt looks at these options. when first value of array is found then return the last value.
    // last line is for saying getopt should stop looking for more options
    static struct option long_options[] = {
        {"cycles", required_argument, 0, 'c'}, // returns c if matched
        {"tf",     required_argument, 0, 't'}, // returns t if matched
        {"help",   no_argument,       0, 'h'}, // returns h if matched
        {"num-cache-levels", required_argument, 0, 1}, // returns 1 if matched
        {"cacheline-size",   required_argument, 0, 2}, // ...
        {"num-lines-l1",     required_argument, 0, 3},
        {"num-lines-l2",     required_argument, 0, 4},
        {"num-lines-l3",     required_argument, 0, 5},
        {"latency-cache-l1", required_argument, 0, 6},
        {"latency-cache-l2", required_argument, 0, 7},
        {"latency-cache-l3", required_argument, 0, 8},
        {"mapping-strategy", required_argument, 0, 9},
        {"detailed-output", no_argument, 0, 'd'},
        {"max-requests", required_argument, 0, 'm'},
        {0, 0, 0, 0} // stop looking for more options. It is required to terminate the struct option[]  array
    };

    // opt will save the character returned by getopt_long()
    // For example: 'c', 't', 'h', or -1
    int option;

    // optind returns the index of which long_option was matched.
    // for tf for example option_index returns 1

    // Handle the switch cases accordingly which value was returned by getopt_long
    while((option = getopt_long(argc, argv, "c:t:hdm:", long_options, NULL)) != -1){
        switch (option) {
            case 'h':
                printf("Usage: %s [OPTIONS] <input_file>\n", argv[0]);
                printf("This program simulates a memory access with a configurable cache hierarchy.\n\n");

                printf("Required:\n");
                printf("  <input_file>               Path to the CSV file of memory requests\n\n");

                printf("Optional arguments:\n");
                printf("  -c, --cycles N             Number of cycles to simulate (uint32_t)\n");
                printf("                             If cycles is 0, simulation runs indefinitely [default: 0]\n");
                printf("  -t, --tf FILE              Trace file path\n");
                printf("  -m, --max-requests         Specify how many requests can be parsed [default: 1024]\n");
                printf("  -h, --help                 Show this help message\n");
                printf("  -d, --detailed-output      Show more details about cache read&write operations and request array before&after the simulation runs\n");
                printf("\n");
                printf("Cache configuration (all optional):\n");
                printf("  --num-cache-levels N       Number of cache levels (1–3) [default: 3]\n");
                printf("  --cacheline-size N         Size of one cache line in bytes [default: 64]\n");
                printf("  --num-lines-l1 N           Number of lines in L1 cache [default: 64]\n");
                printf("  --num-lines-l2 N           Number of lines in L2 cache [default: 128]\n");
                printf("  --num-lines-l3 N           Number of lines in L3 cache [default: 256]\n");
                printf("  --latency-cache-l1 N       Latency of L1 cache in cycles [default: 4]\n");
                printf("  --latency-cache-l2 N       Latency of L2 cache in cycles [default: 10]\n");
                printf("  --latency-cache-l3 N       Latency of L3 cache in cycles [default: 20]\n");
                printf("  --mapping-strategy N       0 = Direct-Mapped, 1 = Fully Associative [default: 0]\n");
                return 0;

                // Here we convert passed cycles value to uint32_t type after checking if the passed value
                // was numerical or not
                // We do the same for all supposed-to-be numerical value passed arguments
            case 'c': {
                char* endptr = NULL;
                errno = 0;
                unsigned long temp = strtoul(optarg, &endptr, 10);
                if (errno || *endptr != '\0' || temp > UINT32_MAX) {
                    fprintf(stderr, "Error: Cycles must be a positive uint32_t value. Got: %lu\n", temp);
                    printf("Program terminated with error\n");
                    return 1;
                }
                cycles = (uint32_t)temp;
                break;
            }
            case 't':
                // save the name of the tracefile into the trace_file variable
                trace_file = optarg;
                break;
                // convert the cache optional string arguments to integers
            case 1: {
                char* endptr = NULL;
                errno = 0;
                unsigned long temp = strtoul(optarg, &endptr, 10);
                if (errno || *endptr != '\0' || temp > UINT32_MAX) {
                    fprintf(stderr, "Error: Invalid numeric value for --num-cache-levels (expected 1, 2, or 3): '%s'\n", optarg);
                    printf("Program terminated with error\n");
                    return 1;
                }
                num_cache_levels = (uint8_t)temp;
                break;
            }
            case 2: {
                char* endptr = NULL;
                errno = 0;
                unsigned long temp = strtoul(optarg, &endptr, 10);
                if (errno || *endptr != '\0' || temp > UINT32_MAX) {
                    fprintf(stderr, "Error: Invalid numeric value for --cacheline-size (expected positive integer): '%s'\n", optarg);
                    printf("Program terminated with error\n");
                    return 1;
                }
                cacheline_size = (uint32_t)temp;
                break;
            }
            case 3: {
                char* endptr = NULL;
                errno = 0;
                unsigned long temp = strtoul(optarg, &endptr, 10);
                if (errno || *endptr != '\0' || temp > UINT32_MAX) {
                    fprintf(stderr, "Error: Invalid numeric value for --num-lines-l1 (expected positive integer): '%s'\n", optarg);
                    printf("Program terminated with error\n");
                    return 1;
                }
                num_lines_l1 = (uint32_t)temp;
                break;
            }
            case 4: {
                char* endptr = NULL;
                errno = 0;
                unsigned long temp = strtoul(optarg, &endptr, 10);
                if (errno || *endptr != '\0' || temp > UINT32_MAX) {
                    fprintf(stderr, "Error: Invalid numeric value for --num-lines-l2 (expected positive integer): '%s'\n", optarg);
                    printf("Program terminated with error\n");
                    return 1;
                }
                num_lines_l2 = (uint32_t)temp;
                break;
            }
            case 5: {
                char* endptr = NULL;
                errno = 0;
                unsigned long temp = strtoul(optarg, &endptr, 10);
                if (errno || *endptr != '\0' || temp > UINT32_MAX) {
                    fprintf(stderr, "Error: Invalid numeric value for --num-lines-l3 (expected positive integer): '%s'\n", optarg);
                    printf("Program terminated with error\n");
                    return 1;
                }
                num_lines_l3 = (uint32_t)temp;
                break;
            }
            case 6: {
                char* endptr = NULL;
                errno = 0;
                unsigned long temp = strtoul(optarg, &endptr, 10);
                if (errno || *endptr != '\0' || temp > UINT32_MAX) {
                    fprintf(stderr, "Error: Invalid numeric value for --latency-cache-l1 (expected positive integer): '%s'\n", optarg);
                    printf("Program terminated with error\n");
                    return 1;
                }
                latency_cache_l1 = (uint32_t)temp;
                break;
            }
            case 7: {
                char* endptr = NULL;
                errno = 0;
                unsigned long temp = strtoul(optarg, &endptr, 10);
                if (errno || *endptr != '\0' || temp > UINT32_MAX) {
                    fprintf(stderr, "Error: Invalid numeric value for --latency-cache-l2 (expected positive integer): '%s'\n", optarg);
                    printf("Program terminated with error\n");
                    return 1;
                }
                latency_cache_l2 = (uint32_t)temp;
                break;
            }
            case 8: {
                char* endptr = NULL;
                errno = 0;
                unsigned long temp = strtoul(optarg, &endptr, 10);
                if (errno || *endptr != '\0' || temp > UINT32_MAX) {
                    fprintf(stderr, "Error: Invalid numeric value for --latency-cache-l3 (expected positive integer): '%s'\n", optarg);
                    printf("Program terminated with error\n");
                    return 1;
                }
                latency_cache_l3 = (uint32_t)temp;
                break;
            }
            case 9: {
                char* endptr = NULL;
                errno = 0;
                unsigned long temp = strtoul(optarg, &endptr, 10);
                if (errno || *endptr != '\0' || temp > UINT32_MAX) {
                    fprintf(stderr, "Error: Invalid numeric value for --mapping-strategy (expected 0 or 1): '%s'\n", optarg);
                    printf("Program terminated with error\n");
                    return 1;
                }
                mapping_strategy = (uint8_t)temp;
                break;
            }

            case 'd': {
                giveDetailedOutput = 1;
                break;
            }

            case 'm': {
                char* endptr = NULL;
                errno = 0;
                unsigned long temp = strtoul(optarg, &endptr, 10);
                if (errno || *endptr != '\0' || temp > SIZE_MAX) {
                    fprintf(stderr, "Error: Invalid numeric value for --max-requests (expected positive integer): '%s'\n", optarg);
                    printf("Program terminated with error\n");
                    return 1;
                }
                max_requests = (size_t)temp;
                break;
            }

            // for invalid return optargs
            default:
                fprintf(stderr, "Error: Unknown or invalid option. Use --help for usage.\n");
                printf("Program terminated with error\n");
                return 1;
        }
    }

    // After parsing all options, option_index points to the first non-optional argument
    // Example:
    //  ./project --cycles 1000 -t tracefile -h
    // in this case argc = 6 (./project ; --cycles ; 1000 ; -t ; tracefile ; -h)
    // At the beginning after --cycles 1000 is parsed, option_index advances to 3
    // Then after -t tracefile is parsed, option_index advances to 5
    // Then after -h is parsed, option_index advances to 6
    // at the end optind = 6, argc = 6. If inputfile had been given, then optind would be 6 and argc would be 8
    if (optind >= argc) {
        fprintf(stderr, "Error: No input file specified.\n");
        printf("Program terminated with error\n");
        return 1;
    }

    // The first non-option argument is the input file
    input_file = argv[optind];

    // Testing the values by printing
    printf("Parsed simulation arguments:\n\n");
    printf("Cycles: %u\n", cycles);
    if (trace_file) {
        printf("Trace file: %s\n", trace_file);
    } else {
        printf("Trace file: (none)\n");
    }
    printf("Input file: %s\n", input_file);
    printf("Max requests: %lu\n", max_requests);

    // Test parser.cpp
    Request* requests = malloc(max_requests * sizeof(Request));
    if (!requests) {
        fprintf(stderr, "Error: Failed to allocate memory for %zu requests\n", max_requests);
        return 1;
    }

    size_t request_count = 0;

    // Validation checks for cache arguments
    if (num_cache_levels < 1 || num_cache_levels > 3) {
        fprintf(stderr, "Error: Number of cache levels must be 1, 2, or 3. Got: %u\n", num_cache_levels);
        printf("Program terminated with error\n");
        return 1;
    }

    if (mapping_strategy != 0 && mapping_strategy != 1) {
        fprintf(stderr, "Error: Mapping strategy must be 0 (direct-mapped) or 1 (fully associative). Got: %u\n", mapping_strategy);
        printf("Program terminated with error\n");
        return 1;
    }

    if (cacheline_size <= 0 || cacheline_size > UINT32_MAX) {
        fprintf(stderr, "Error: Cacheline size must be a positive uint32_t number. Got: %u\n", cacheline_size);
        printf("Program terminated with error\n");
        return 1;
    }

    if (num_lines_l1 <= 0 || num_lines_l2 <= 0 || num_lines_l3 <= 0) {
        fprintf(stderr, "Error: Each cache level must have a positive number of lines. Got: L1=%u, L2=%u, L3=%u\n",
                num_lines_l1, num_lines_l2, num_lines_l3);
        printf("Program terminated with error\n");
        return 1;
    }

    if (num_lines_l1 > UINT32_MAX || num_lines_l2 > UINT32_MAX || num_lines_l3 > UINT32_MAX) {
        fprintf(stderr, "Error: Each cache level must have a positive number of lines which are valid uint32_t numbers. Got: L1=%u, L2=%u, L3=%u\n",
                num_lines_l1, num_lines_l2, num_lines_l3);
        printf("Program terminated with error\n");
        return 1;
    }

    if (latency_cache_l1 <= 0 || latency_cache_l2 <= 0 || latency_cache_l3 <= 0) {
        fprintf(stderr, "Error: Each cache level must have positive latency. Got: L1 Latency=%u, L2 Latency=%u, L3 Latency=%u\n",
                latency_cache_l1, latency_cache_l2, latency_cache_l3);
        printf("Program terminated with error\n");
        return 1;
    }

    if (latency_cache_l1 > UINT32_MAX || latency_cache_l2 > UINT32_MAX || latency_cache_l3 > UINT32_MAX) {
        fprintf(stderr, "Error: Each cache level must have a positive latency which are valid uint32_t numbers. Got: L1 Latency=%u, L2 Latency=%u, L3 Latency=%u\n",
                latency_cache_l1, latency_cache_l2, latency_cache_l3);
        printf("Program terminated with error\n");
        return 1;
    }


    if (!(num_lines_l1 < num_lines_l2 && num_lines_l2 < num_lines_l3)) {
        fprintf(stderr, "Error: Number of lines must strictly increase: L1 < L2 < L3. Got: L1=%u, L2=%u, L3=%u\n",
                num_lines_l1, num_lines_l2, num_lines_l3);
        printf("Program terminated with error\n");
        return 1;
    }

    if (!(latency_cache_l1 < latency_cache_l2 && latency_cache_l2 < latency_cache_l3)) {
        fprintf(stderr, "Error: Latencies must strictly increase: L1 < L2 < L3. Got: L1=%u, L2=%u, L3=%u\n",
                latency_cache_l1, latency_cache_l2, latency_cache_l3);
        printf("Program terminated with error\n");
        return 1;
    }

    // Parse the input CSV into the array
    if (!parse_csv_request_file(input_file, requests, &request_count, max_requests)) {
        fprintf(stderr, "Error: Failed to parse input file <%s>.\n", input_file);
        printf("Program terminated with error\n");
        return 1;
    }

    // Print out the parsed values of the requests.csv file

    if (giveDetailedOutput) {
        printf("Parsed %zu requests: \n", request_count);
        for (size_t i = 0; i < request_count; i++) {
            Request req = requests[i];
            printf("Type: %s, Addr: %u (0x%X), Data: %u (0x%X)\n",
                req.w == 1 ? "Write" : "Read",
                req.addr, req.addr,
                req.data, req.data);
        }
    }
    else {
        printf("Parsed %zu requests\n", request_count);
    }


    // Print out the parsed values of the cache arguments
    printf("\nParsed Cache Values:\n");
    printf("Number of Cache Levels: %u\n", num_cache_levels);
    printf("Cacheline Size: %u bytes\n", cacheline_size);
    printf("L1 Lines: %u, L2 Lines: %u, L3 Lines: %u\n", num_lines_l1, num_lines_l2, num_lines_l3);
    printf("L1 Latency: %u, L2 Latency: %u, L3 Latency: %u\n", latency_cache_l1, latency_cache_l2, latency_cache_l3);
    printf("Mapping Strategy: %s (%u)\n",
           mapping_strategy == 0 ? "Direct-Mapped" :
           mapping_strategy == 1 ? "Fully Associative" : "Unknown",
           mapping_strategy);



    // we initialize an empty actual result struct so that this
    // result object could be filled with values via run_simulation method
    Result result = {0};

    // Run the SystemC simulation and store the status in sim_status
    // we pass the address of the result, i.e. we pass a pointer to our with zero-initialized result object
    int sim_status = run_simulation(
        &result,
        requests,
        request_count,
        cycles,
        num_cache_levels,
        cacheline_size,
        num_lines_l1,
        num_lines_l2,
        num_lines_l3,
        latency_cache_l1,
        latency_cache_l2,
        latency_cache_l3,
        mapping_strategy,
        trace_file,
        giveDetailedOutput
    );

    if (sim_status != 0) {
        fprintf(stderr, "Error: Simulation failed.\n");
        return 1;
    }

    // Print the results yey
    printf("\nSimulation Finished.\n");
    printf("Cycles used: %u ns\n", (result.cycles / 1000));
    printf("Cache Hits: %u\n", result.hits);
    printf("Cache Misses: %u\n", result.misses);

    // Print the read datas
    if (giveDetailedOutput) {
        printf("Processed %zu requests at the end: \n", request_count);
        for (size_t i = 0; i < request_count; i++) {
            Request req = requests[i];
            if (req.w == 0) {
                printf("Read, Addr: %u (0x%X), Data: %u (0x%X)\n",
                 req.addr, req.addr,
                 req.data, req.data);
            }
    }

    }
    free(requests);

    printf("\nProgram ended successfully\n");
    return 0;
}