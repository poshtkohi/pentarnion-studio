#pragma once

#include <atomic>

class QString;

namespace penta {

// Archive a regular file or folder. The published ZIP has the selected
// item's name at its root and is created only after all entries are written.
bool createProjectZip(const QString& sourcePath, const QString& destinationPath,
                      QString* error = nullptr, const std::atomic_bool* cancelled = nullptr);

} // namespace penta
