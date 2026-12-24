#pragma once

#include "core/dock/dock_model.h"
#include <memory>
#include <string>
#include <vector>

namespace lume::platform::windows {

class DesktopSearchIndex final {
public:
    struct Results {
        std::vector<dock::Entry> entries;
        unsigned revision = 0;
        bool indexing = false;
        bool limited = false;
    };
    DesktopSearchIndex();
    ~DesktopSearchIndex();
    void Request(std::string query, bool rebuild = false);
    Results Read(const std::string& query) const;
    unsigned Revision() const;
    void Stop();
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}
