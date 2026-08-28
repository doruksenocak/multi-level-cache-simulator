//
// Created by Doruk Senocak on 29.06.2025.
//

#include "request.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <errno.h>


// Checks if a string contains any whitespace character
int contains_space(const char* string) {
    while (*string) {
        if (isspace((unsigned char)*string))
            return 1;
        string++;
    }
    return 0;
}

// The function of count is when we use this method in main.c we can track there how many requests had been parsed with the help of the line (*count = request_count;) at the end
int parse_csv_request_file(const char* file_name, Request* requests, size_t* count, size_t max_requests) {
    //open the file
    FILE* file = fopen(file_name, "r");

    // check if file can be opened
    if (file == NULL) {
        fprintf(stderr, "Failed to open file '%s'\n", file_name);
        return 0;
    }

    // set the file pointer to the end of the file
    fseek(file, 0, SEEK_END);
    // get the file size
    long filesize = ftell(file);
    // reset the file pointer to the start of the file
    fseek(file, 0, SEEK_SET);

    // check if the file is empty or unreadable
    if (filesize <= 0) {
        fclose(file);
        fprintf(stderr, "Error: File is empty or unreadable\n");
        return 0;
    }

    // allocate memory for full file content as string
    char* code = (char*)malloc(filesize + 1);

    // check if memory could be allocated for full file content
    if (code == NULL) {
        fclose(file);
        fprintf(stderr, "Error: Failed to allocate memory for file contents\n");
        return 0;
    }

    // read the full file into code byte by byte (size=1) for filesize times
    fread(code, 1, filesize, file);
    // done reading
    fclose(file);
    // null-terminate code
    code[filesize] = '\0';

    // moving pointer to the current line we are parsing from code
    char* line = code;
    // how many requests we parsed so far
    size_t request_count = 0;

    // we should skip the header line (Type,Address,Data)
    // strchr looks and returns a pointer for the \n escape character inside the string
    char* next_line = strchr(line, '\n');
    // check if header line was found
    if (next_line == NULL) {
        fprintf(stderr, "No header line found.\n");
        free(code);
        return 0;
    }

    // Check if the header line is exactly in this format down below:
    // Type,Address,Data
    size_t header_length = next_line - line;
    char* header_line = (char*)malloc(header_length + 1);
    strncpy(header_line, line, header_length);
    header_line[header_length] = '\0';

    if (strcmp(header_line, "Type,Address,Data") != 0) {
        fprintf(stderr, "Error: Invalid header. The valid format is -> 'Type,Address,Data' but got '%s'\n", header_line);
        free(header_line);
        free(code);
        return 0;
    }
    free(header_line);

    // move line pointer to the char after \n
    line = next_line + 1;

    // loop until our pointer points to the end of the file content
    while (*line != '\0') {
        // new line pointer points to the newline char
        char* new_line = strchr(line, '\n');
        // if new line is found isolate the current line with null-terminator
        if (new_line != NULL) {
            *new_line = '\0';
        }

        // Terminate if line contains whitespace
        if (contains_space(line)) {
            fprintf(stderr, "Error: Line contains whitespace: '%s'\n", line);
            free(code);
            return 0;
        }

        // This part is to check whether there is a comma after the data in W type request lines
        // Count commas in the current line
        int comma_count = 0;
        for (char* p = line; *p != '\0'; p++) {
            if (*p == ',')
                comma_count++;
        }

        // If it's a W type request with more than 2 commas, terminate
        if (line[0] == 'W' && comma_count > 2) {
            fprintf(stderr, "Error: Write request has too many fields or too many commas: '%s'\n", line);
            free(code);
            return 0;
        }

        // Allocate memory as big as the length of a line for each buffer of a line (type, address, data)
        // At worst case each filed could be at most as long as our current line
        char* type_buffer = (char*)malloc(strlen(line) + 1);
        char* addr_buffer = (char*)malloc(strlen(line) + 1);
        char* data_buffer = (char*)malloc(strlen(line) + 1);

        // Check if memory was allocated for the buffers
        if (!type_buffer || !addr_buffer || !data_buffer) {
            fprintf(stderr, "Memory allocation failed\n");
            free(type_buffer);
            free(addr_buffer);
            free(data_buffer);
            free(code);
            return 0;
        }

        // Use an array to simplify buffer writing by field index: 0 = type, 1 = addr, 2 = data
        char* buffers[] = {type_buffer, addr_buffer, data_buffer};
        int buffer_field_index = 0;
        int buffer_char_index = 0;

        // this the while loop for filling in the buffers with its associated content
        // loop until the end of line is reached. Fill buffers one char at a time via cursor
        char* cursor = line;
        while (*cursor != '\0') {
            if (*cursor == ',') {
                buffers[buffer_field_index][buffer_char_index] = '\0';

                // If too many commas are found, terminate
                if (buffer_field_index >= 2) {
                    if (*(cursor + 1) != '\0') {
                        fprintf(stderr, "Error: There are too many fields or extra comma in line: '%s'\n", line);
                        free(type_buffer);
                        free(addr_buffer);
                        free(data_buffer);
                        free(code);
                        return 0;
                    }
                }
                buffer_field_index++;
                buffer_char_index = 0;
            } else {
                buffers[buffer_field_index][buffer_char_index++] = *cursor;
            }
            cursor++;
        }

        // Null-terminate last field
        buffers[buffer_field_index][buffer_char_index] = '\0';

        // Check if there are more than 3 fields and if so terminate
        if (buffer_field_index >= 3) {
            fprintf(stderr, "Error: There are too many fields in line: '%s'\n", line);
            free(type_buffer);
            free(addr_buffer);
            free(data_buffer);
            free(code);
            return 0;
        }

        Request request;

        // Determine the type if it is Write or Read or it's an invalid request
        if (strcmp(type_buffer, "W") == 0) {
            request.w = 1;
        } else if (strcmp(type_buffer, "R") == 0) {
            request.w = 0;
        } else {
            fprintf(stderr, "Error: Invalid request type '%s'\n", type_buffer);
            free(type_buffer);
            free(addr_buffer);
            free(data_buffer);
            free(code);
            return 0;
        }

        // Check if address is empty before conversion
        if (addr_buffer[0] == '\0') {
            fprintf(stderr, "Error: Address field is empty\n");
            free(type_buffer);
            free(addr_buffer);
            free(data_buffer);
            free(code);
            return 0;
        }

        // Terminate if the address is negative
        errno = 0;
        if (addr_buffer[0] == '-') {
            fprintf(stderr, "Error: Address cannot be negative: '%s'\n", addr_buffer);
            free(type_buffer); free(addr_buffer); free(data_buffer); free(code);
            return 0;
        }
        char* endptr = NULL;
        // Convert the address from string to number no matter what it's base is
        unsigned long addr = strtoul(addr_buffer, &endptr, 0);
        // Check if address is invalid or its value exceeds the max value of uint32
        if (errno || *endptr != '\0' || addr > UINT32_MAX) {
            fprintf(stderr, "Error: Invalid or out-of-range address '%s'\n", addr_buffer);
            free(type_buffer); free(addr_buffer); free(data_buffer); free(code);
            return 0;
        }
        request.addr = (uint32_t)addr;

        if (request.w == 1) {
            // If the type is Write, we must have valid data
            if (*data_buffer == '\0') {
                fprintf(stderr, "Error: Write request missing data\n");
                free(type_buffer);
                free(addr_buffer);
                free(data_buffer);
                free(code);
                return 0;
            }
            errno = 0;
            // Terminate if the data is negative
            if (data_buffer[0] == '-') {
                fprintf(stderr, "Error: Data cannot be negative: '%s'\n", data_buffer);
                free(type_buffer);
                free(addr_buffer);
                free(data_buffer);
                free(code);
                return 0;
            }
            unsigned long data = strtoul(data_buffer, &endptr, 0);
            // Terminate if the data is invalid or it exceeds the max value of uint32
            if (errno || *endptr != '\0' || data > UINT32_MAX) {
                fprintf(stderr, "Error: Invalid or out-of-range data '%s'\n", data_buffer);
                free(type_buffer);
                free(addr_buffer);
                free(data_buffer);
                free(code);
                return 0;
            }
            request.data = (uint32_t)data;
        }
        else {
            // If the type is Read it must be empty
            if (*data_buffer != '\0') {
                fprintf(stderr, "Error: Read request must not have data\n");
                free(type_buffer);
                free(addr_buffer);
                free(data_buffer);
                free(code);
                return 0;
            }
            request.data = 0;
        }

        // Terminate if request count is greater than maximum request capacity
        if (request_count >= max_requests) {
            fprintf(stderr, "Error: Number of requests cannot be greater than maximum request capacity. Max requests you entered: %lu\n", max_requests);
            free(type_buffer);
            free(addr_buffer);
            free(data_buffer);
            free(code);
            return 0;
        }

        // Put the request into the requests' array and increment the request_count
        requests[request_count++] = request;

        // Clean up memory
        free(type_buffer);
        free(addr_buffer);
        free(data_buffer);

        // Move to the next line
        if (new_line != NULL) {
            line = new_line + 1;
        }
        else {
            break;
        }

    }

    // Pass the number of requests into count
    *count = request_count;

    free(code);
    return 1;
}


