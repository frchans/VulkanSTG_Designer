// =============================================================================
// TestProjectFolder — coverage for the launcher's Delete Project helper.
//
// The helper is the only Designer code path that recursively deletes a user
// folder, so the tests pin down both halves of its contract:
//   1. a successful delete removes the project folder itself, every hidden file
//      (.git/, .DS_Store) and nested content, and never touches the parent folder;
//   2. every safety refusal holds (ordinary folders, symbolic-link roots, the
//      filesystem root / home / working directory) and leaves the folder intact.
//
// All tests use a QTemporaryDir, so nothing outside the system temp directory is
// read or modified.
// =============================================================================

#include "TestHarness.hpp"

#include "framework/project/ProjectFolder.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QTemporaryDir>

namespace
{
    bool writeFile(const QString &path, const QByteArray &contents = QByteArrayLiteral("x"))
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly)) { return false; }
        return file.write(contents) == contents.size();
    }

    // A miniature project folder with the parts that matter for deletion: the
    // manifest, nested content, hidden editor/VCS files, a vendor tree and build
    // output (empty directories must disappear too).
    QString makeProjectTree(const QString &parent, const QString &name)
    {
        const QString root = QDir(parent).filePath(name);
        writeFile(root + QStringLiteral("/project.vstg.json"), QByteArrayLiteral("{}"));
        writeFile(root + QStringLiteral("/Content/game.json"), QByteArrayLiteral("{}"));
        writeFile(root + QStringLiteral("/Content/stages/stage_01.json"), QByteArrayLiteral("{}"));
        writeFile(root + QStringLiteral("/.DS_Store"));
        writeFile(root + QStringLiteral("/.git/config"), QByteArrayLiteral("[core]"));
        writeFile(root + QStringLiteral("/vendor/VulkanSTG_Engine/CMakeLists.txt"));
        QDir().mkpath(root + QStringLiteral("/Builds/debug/bin"));
        return root;
    }
} // namespace

TEST (project_folder_delete_removes_folder_and_contents)
{
    QTemporaryDir temp;
    CHECK(temp.isValid());
    const QString root = makeProjectTree(temp.path(), QStringLiteral("DemoProject"));
    CHECK(QFileInfo::exists(root + QStringLiteral("/project.vstg.json")));
    CHECK(QFileInfo::exists(root + QStringLiteral("/.git/config")));
    CHECK(QDir(root + QStringLiteral("/Builds/debug/bin")).exists());

    QString error;
    EXPECT_TRUE(vstg::designer::deleteProjectFolder(root, &error));
    EXPECT_TRUE(error.isEmpty());
    // The folder itself is gone: no empty project directory is left behind.
    EXPECT_FALSE(QFileInfo::exists(root));
    EXPECT_FALSE(QDir(root).exists());
    EXPECT_FALSE(QFileInfo::exists(root + QStringLiteral("/project.vstg.json")));
    // Deleting a project never touches its parent folder (e.g. ~/stgProjects).
    EXPECT_TRUE(QFileInfo(temp.path()).isDir());
}

TEST (project_folder_delete_accepts_manifest_path_and_trailing_separator)
{
    QTemporaryDir temp;
    CHECK(temp.isValid());
    const QString root = makeProjectTree(temp.path(), QStringLiteral("ManifestProject"));
    const QString manifest = root + QStringLiteral("/project.vstg.json");

    QString error;
    EXPECT_TRUE(vstg::designer::deleteProjectFolder(manifest, &error));
    EXPECT_TRUE(error.isEmpty());
    EXPECT_FALSE(QFileInfo::exists(root));

    // A trailing separator is accepted too (Finder/Explorer copy-paste form).
    const QString second = makeProjectTree(temp.path(), QStringLiteral("TrailingProject"));
    error.clear();
    EXPECT_TRUE(vstg::designer::deleteProjectFolder(second + QStringLiteral("/"), &error));
    EXPECT_TRUE(error.isEmpty());
    EXPECT_FALSE(QFileInfo::exists(second));
}

TEST (project_folder_delete_already_missing_is_ok)
{
    QTemporaryDir temp;
    CHECK(temp.isValid());
    const QString missing = QDir(temp.path()).filePath(QStringLiteral("GoneProject"));
    QString error;
    // Stale recent-projects entries must be cleanable: nothing left to delete is
    // a success, not an error.
    EXPECT_TRUE(vstg::designer::deleteProjectFolder(missing, &error));
    EXPECT_TRUE(error.isEmpty());
}

TEST (project_folder_delete_refuses_plain_folder)
{
    QTemporaryDir temp;
    CHECK(temp.isValid());
    const QString folder = QDir(temp.path()).filePath(QStringLiteral("NotAProject"));
    CHECK(QDir().mkpath(folder));
    CHECK(writeFile(folder + QStringLiteral("/notes.txt")));

    QString error;
    EXPECT_FALSE(vstg::designer::deleteProjectFolder(folder, &error));
    EXPECT_FALSE(error.isEmpty());
    // A folder without project.vstg.json is never removed.
    EXPECT_TRUE(QFileInfo::exists(folder + QStringLiteral("/notes.txt")));
}

#ifndef Q_OS_WIN
TEST (project_folder_delete_refuses_symlink_root)
{
    QTemporaryDir temp;
    CHECK(temp.isValid());
    const QString real = makeProjectTree(temp.path(), QStringLiteral("LinkedProject"));
    const QString link = QDir(temp.path()).filePath(QStringLiteral("LinkedProjectLink"));
    CHECK(QFile::link(real, link));
    CHECK(QFileInfo(link).isSymLink());

    QString error;
    EXPECT_FALSE(vstg::designer::deleteProjectFolder(link, &error));
    EXPECT_FALSE(error.isEmpty());
    // Deleting through a link must not empty the target or leave a dangling link.
    EXPECT_TRUE(QFileInfo::exists(real + QStringLiteral("/project.vstg.json")));
    EXPECT_TRUE(QFileInfo::exists(link));
}
#endif

TEST (project_folder_delete_refuses_protected_folders)
{
    QString error;
    EXPECT_FALSE(vstg::designer::deleteProjectFolder(QDir::rootPath(), &error));
    EXPECT_FALSE(error.isEmpty());

    error.clear();
    EXPECT_FALSE(vstg::designer::deleteProjectFolder(QDir::homePath(), &error));
    EXPECT_FALSE(error.isEmpty());

    error.clear();
    EXPECT_FALSE(vstg::designer::deleteProjectFolder(QDir::currentPath(), &error));
    EXPECT_FALSE(error.isEmpty());
}
