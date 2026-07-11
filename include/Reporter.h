#pragma once

#include "DuplicateFinder.h"

#include <cstdint>
#include <vector>
#include <ostream>

using namespace std;

class Reporter
{
public:
    void print_summary(ostream &out,
                       size_t files_scanned,
                       uintmax_t total_bytes,
                       const vector<DuplicateGroup> &groups,
                       const string &scan_time,
                       double elapsed_seconds) const;

    void print_groups(ostream &out, const vector<DuplicateGroup> &groups) const;

private:
    static string human_size(uintmax_t bytes);
};