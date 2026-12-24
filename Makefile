# SamVerilogSim: `make -j` 로 build/vsim 을 만든다.
CXX ?= g++
CXXFLAGS ?= -O2 -g1
CXXFLAGS += -std=c++20 -Wall -Wno-misleading-indentation -MMD -MP
SRCS := $(wildcard src/*.cpp)
OBJS := $(SRCS:src/%.cpp=build/obj/%.o)

build/vsim: $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)
build/obj/%.o: src/%.cpp | build/obj
	$(CXX) $(CXXFLAGS) -c -o $@ $<
build/obj:
	mkdir -p $@
check: build/vsim
	./verify.sh
clean:
	rm -rf build/obj build/vsim
.PHONY: check clean
-include $(OBJS:.o=.d)
