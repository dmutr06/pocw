#pragma once

#include <filesystem>

#include "crow/crow_all.h"

#include "api.h"

void register_routes(crow::SimpleApp& app, Api& api, const std::filesystem::path& web_root = {});
