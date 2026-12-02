#pragma once

// =============================================================================
// ProjectFolder — filesystem operations on a project folder.
//
// The launcher's project rows own one destructive command: deleting a project
// removes the whole project folder from disk (manifest, Content/, Source/,
// vendor/, build output — everything), including the folder itself, so no empty
// project directory is left behind.
//
// The helper is independent of the engine-backed Project class so it can be used
// before a project is ever opened and unit-tested with Qt only. Because it is
// driven by a recent-projects entry, it refuses to touch anything that is not a
// plausible project folder:
//
//   * the folder must contain project.vstg.json (a project root, not a parent
//     folder that merely contains projects);
//   * a symbolic-link project root is refused — deleting through the link would
//     wipe the target's contents and leave a dangling link;
//   * the filesystem root, the user's home directory, the Designer executable
//     directory, the current working directory and every ancestor of those are
//     refused (a stale or hostile recents entry must not be able to delete one);
//   * a folder that no longer exists counts as deleted, so stale entries can be
//     cleaned up.
//
// Failures leave `error` with a human-readable English reason (the same
// convention as Project::renameProjectFolder); whatever could be deleted before
// the failure stays deleted.
// =============================================================================

#include <QString>

namespace vstg::designer
{
    // Deletes `directory` — a project root folder or its project.vstg.json path —
    // and everything inside it, including the folder itself. Returns true when the
    // folder is gone afterwards.
    bool deleteProjectFolder(const QString &directory, QString *error = nullptr);
} // namespace vstg::designer
