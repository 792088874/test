CXX      := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -pthread -Wno-dangling-reference -Wno-template-id-cdtor
LDFLAGS  := -lws2_32 -lmswsock -pthread

SRCDIR   := backend/src
DEPDIR   := deps

# Header-only library paths
INCLUDES := -Ibackend/include \
            -Ibackend/src \
            -I$(DEPDIR)/asio-asio-1-30-2/asio/include \
            -I$(DEPDIR)/websocketpp-0.8.2 \
            -I$(DEPDIR)/spdlog-1.13.0/include \
            -I$(DEPDIR)

ASIO_DEF := -DASIO_STANDALONE -D_WIN32_WINNT=0x0601
CXX11_DEF := -D_WEBSOCKETPP_CPP11_THREAD_

SOURCES := $(SRCDIR)/main.cpp \
           $(SRCDIR)/core/thread_pool.cpp \
           $(SRCDIR)/core/data_queue.cpp \
           $(SRCDIR)/core/pipeline.cpp \
           $(SRCDIR)/protocol/protocol_def.cpp \
           $(SRCDIR)/protocol/decoder.cpp \
           $(SRCDIR)/protocol/encoder.cpp \
           $(SRCDIR)/network/udp_receiver.cpp \
           $(SRCDIR)/network/ws_server.cpp \
           $(SRCDIR)/network/http_server.cpp \
           $(SRCDIR)/network/peer_discovery.cpp

OBJECTS := $(SOURCES:.cpp=.o)
TARGET  := ctsim_backend.exe

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

$(SRCDIR)/%.o: $(SRCDIR)/%.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(ASIO_DEF) $(CXX11_DEF) -c -o $@ $<

# http_server.cpp uses native Winsock2 (no Asio), no special flags needed

clean:
	del /Q $(subst /,\,$(OBJECTS)) $(TARGET) 2>nul || exit 0

run: $(TARGET)
	./$(TARGET)

test_http: test_full_link.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(ASIO_DEF) $(CXX11_DEF) -o $@.exe test_full_link.cpp \
		$(SRCDIR)/core/thread_pool.cpp \
		$(SRCDIR)/core/data_queue.cpp \
		$(SRCDIR)/core/pipeline.cpp \
		$(SRCDIR)/protocol/protocol_def.cpp \
		$(SRCDIR)/protocol/decoder.cpp \
		$(SRCDIR)/protocol/encoder.cpp \
		$(SRCDIR)/network/udp_receiver.cpp \
		$(SRCDIR)/network/ws_server.cpp \
		$(SRCDIR)/network/http_server.cpp \
		$(LDFLAGS)

test_ws_http: test_ws_http.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(ASIO_DEF) $(CXX11_DEF) -o $@.exe test_ws_http.cpp \
		$(SRCDIR)/network/ws_server.cpp \
		$(SRCDIR)/network/http_server.cpp \
		$(LDFLAGS)
