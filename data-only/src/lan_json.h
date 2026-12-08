#pragma once
#include <WebServer.h>

// Bounded JSON endpoints sharing the management HTTP server.
namespace LanJson {
// Shared by local writes, remote downloads and the directory API.
#ifndef C3_DATASET_LIMIT
#define C3_DATASET_LIMIT 64
#endif
static constexpr unsigned ENDPOINT_LIMIT=C3_DATASET_LIMIT;
static_assert(ENDPOINT_LIMIT>=1&&ENDPOINT_LIMIT<=64,"Unsupported dataset slot count");
static constexpr unsigned MAX_BYTES=256*1024;
class JsonStage;
using Download = bool (*)(const String& url, JsonStage& output, String& error);
using Progress = void (*)();
void begin(WebServer& server, bool (*authorizeWrite)(), bool (*authorizeRead)(), Download download=nullptr, Progress progress=nullptr);
void pollReads();
void tick(); // At most one due source; caller yields to HTTP and OTA.
}
