#pragma once
#include <regex>
#include <chrono>
#include <memory>
#include <array>
#include <vector>
#include <string>
#include <fstream>
#include <algorithm>
#include <filesystem>
#include <windows.h>

#include "simdjson.h"

#include "network.h"
#include "utils.h"

#pragma comment(lib, "libcurl.lib")