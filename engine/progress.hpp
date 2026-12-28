#pragma once

#include <iostream>
#include <string>

inline void progress(int done, int total, const std::string& extra = "") {
    const int width = 30;
    const int filled = width * done / total;
    std::cerr << "\r[" << std::string(filled, '#')
              << std::string(width - filled, '.') << "] " << done << '/'
              << total << ' ' << extra << std::flush;
}

inline void clear_progress() {
    std::cerr << '\r' << std::string(78, ' ') << '\r' << std::flush;
}