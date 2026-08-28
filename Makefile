# ---------------------------------------
# CONFIGURATION BEGIN
# ---------------------------------------

# target name for the executable
TARGET := project

SYSTEMC_HOME := /Users/doruksenocak/Desktop/systemc
# path to systemc installation
SCPATH := $(SYSTEMC_HOME)

# src directory for c/c++ files
SRC_DIR := src
# include directory for header files
INC_DIR := include

# arguments for the c/c++ compilers
ASANFLAGS = -fsanitize=address
CFLAGS := -std=c17 -I$(INC_DIR) $(ASANFLAGS)
CXXFLAGS := -std=c++14 -I$(SCPATH)/include -I$(INC_DIR) $(ASANFLAGS)
LDFLAGS := -L"$(SCPATH)/lib" -lsystemc -lm $(ASANFLAGS)

# c and cpp files
C_SRCS := src/main.c src/parser.c
CPP_SRCS := src/simulation.cpp

# Object files
C_OBJS = $(C_SRCS:.c=.o)
CPP_OBJS = $(CPP_SRCS:.cpp=.o)

C_HEADERS := include/request.h include/result.h
CPP_HEADERS := include/main_memory.hpp include/memory_cache.hpp include/memory_cache_LX.hpp include/simulation_controller.hpp

# ---------------------------------------
# CONFIGURATION END
# ---------------------------------------

# Determine if clang or gcc is available
CXX := $(shell command -v g++ || command -v clang++)
ifeq ($(strip $(CXX)),)
    $(error Neither clang++ nor g++ is available. Exiting.)
endif

CC := $(shell command -v gcc || command -v clang)
ifeq ($(strip $(CC)),)
    $(error Neither clang nor g is available. Exiting.)
endif

# Add rpath except for MacOS (for Linux)
UNAME_S := $(shell uname -s)
ifneq ($(UNAME_S), Darwin)
    CXXFLAGS += -Wl,-rpath=$(SCPATH)/lib
endif

# default to release build
all: release

# Rule to compile .c files to .o files
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# Rule to compile .cpp files to .o files
%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Debug build
debug: CXXFLAGS += -g
debug: $(TARGET)

# Release build
release: CXXFLAGS += -O2
release: $(TARGET)

# Rule to link object files to executable
$(TARGET): $(C_OBJS) $(CPP_OBJS)
	$(CXX) $(CXXFLAGS) $(C_OBJS) $(CPP_OBJS) $(LDFLAGS) -o $(TARGET) && rm -rf src/*.o

# remove the project executable when make clean
clean:
	rm -f $(TARGET)


.PHONY: all debug release clean