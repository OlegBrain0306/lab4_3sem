#pragma once

#include <span>
#include <string_view>

using Arguments = std::span<const std::string_view>;

int runTask1(Arguments arguments);
int runTask2(Arguments arguments);
int runTask3(Arguments arguments);
int parseInteger(std::string_view text, int minimum, int maximum);
