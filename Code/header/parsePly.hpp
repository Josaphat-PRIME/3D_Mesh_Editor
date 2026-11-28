#pragma once

#include <string>
#include <vector>

void parsePLY(
    const std::string& filename,
    std::vector<std::vector<float>>& V,
    std::vector<std::vector<int>>& F
);