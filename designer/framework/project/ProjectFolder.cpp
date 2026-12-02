#include "framework/project/ProjectFolder.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QStringList>

namespace vstg::designer
{
    namespace
    {
        constexpr const char *kManifestName = "project.vstg.json";

        void setError(QString *error, const QString &message)
        {
            if (error != nullptr) { *error = message; }
        }

        // Accepts a project root folder or its project.vstg.json path (like
        // Project::summarize()/renameProjectFolder()) and returns the cleaned
        // absolute project root. An empty result means "no usable folder given";
        // `error` is already set in that case.
        QString projectRoot(const QString &directory, QString *error)
        {
            const QString trimmed = directory.trimmed();
            if (trimmed.isEmpty())
            {
                setError(error, QStringLiteral("No project folder given."));
                return {};
            }
            const QFileInfo info(trimmed);
            QString root;
            if (info.isFile())
            {
                if (info.fileName() != QLatin1String(kManifestName))
                {
                    setError(error, QStringLiteral("Not a project folder: %1")
                             .arg(QDir::toNativeSeparators(trimmed)));
                    return {};
                }
                root = info.absolutePath();
            } else { root = info.absoluteFilePath(); }
            return QDir::cleanPath(root);
        }

        bool samePath(const QString &left, const QString &right)
        {
            if (left.isEmpty() || right.isEmpty()) { return false; }
#ifdef Q_OS_WIN
            return QString::compare(QDir::cleanPath(left), QDir::cleanPath(right),
                                    Qt::CaseInsensitive) == 0;
#else
            return QDir::cleanPath(left) == QDir::cleanPath(right);
#endif
        }

        // True when `candidate` is `path` itself or one of its ancestors. Compared
        // per path segment so "/home/user2" is not treated as a child of "/home/user".
        bool isSameOrAncestor(const QString &candidate, const QString &path)
        {
            if (candidate.isEmpty() || path.isEmpty()) { return false; }
            const QString parent = QDir::cleanPath(candidate);
            const QString child = QDir::cleanPath(path);
            if (samePath(parent, child)) { return true; }
            QString prefix = parent;
            if (!prefix.endsWith(QLatin1Char('/'))) { prefix += QLatin1Char('/'); }
#ifdef Q_OS_WIN
            return child.startsWith(prefix, Qt::CaseInsensitive);
#else
            return child.startsWith(prefix);
#endif
        }

        QString canonicalPath(const QString &path) { return QFileInfo(path).canonicalFilePath(); }

        // Re-grants owner/user access so a second removeRecursively() can delete
        // files that an earlier editor/checkout left read-only (mostly Windows).
        void widenPermissions(const QString &root)
        {
            const auto widen = [](const QString &path)
            {
                QFile file(path);
                const QFileDevice::Permissions permissions =
                        file.permissions() | QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                        QFileDevice::ExeOwner | QFileDevice::ReadUser | QFileDevice::WriteUser |
                        QFileDevice::ExeUser;
                file.setPermissions(permissions);
            };
            widen(root);
            QDirIterator it(root,
                            QDir::AllEntries | QDir::Hidden | QDir::System |
                                    QDir::NoDotAndDotDot,
                            QDirIterator::Subdirectories);
            while (it.hasNext())
            {
                it.next();
                if (it.fileInfo().isSymLink()) { continue; }
                widen(it.filePath());
            }
        }

        // Refuses the filesystem root, the user's home directory, the executable
        // directory, the working directory and every ancestor of those, so a stale
        // or hostile recent-projects entry can never wipe a system, home or
        // installation folder.
        bool isProtectedFolder(const QString &canonicalRoot)
        {
            const QStringList anchors = {
                canonicalPath(QDir::rootPath()),
                canonicalPath(QDir::homePath()),
                canonicalPath(QCoreApplication::applicationDirPath()),
                canonicalPath(QDir::currentPath()),
            };
            for (const QString &anchor: anchors)
            {
                if (isSameOrAncestor(canonicalRoot, anchor)) { return true; }
            }
            return false;
        }

        bool removeFolderTree(const QString &canonicalRoot, const QString &rootPath)
        {
            QDir(canonicalRoot).removeRecursively();
            if (QFileInfo::exists(canonicalRoot))
            {
                widenPermissions(canonicalRoot);
                QDir(canonicalRoot).removeRecursively();
            }
            // The user-visible path is checked as well: a delete that only emptied
            // the folder (or a symlinked temp path) must not leave an empty project
            // directory behind.
            return !QFileInfo::exists(canonicalRoot) && !QFileInfo::exists(rootPath);
        }
    } // namespace

    bool deleteProjectFolder(const QString &directory, QString *error)
    {
        if (error != nullptr) { error->clear(); }
        const QString root = projectRoot(directory, error);
        if (root.isEmpty()) { return false; }

        const QFileInfo rootInfo(root);
        // A project root that is itself a symbolic link must not be followed:
        // QDir::removeRecursively() would empty the link target and leave both the
        // link and the target folder behind.
        if (rootInfo.isSymLink())
        {
            setError(error, QStringLiteral(
                            "The project folder is a symbolic link; refusing to delete it: %1")
                            .arg(QDir::toNativeSeparators(root)));
            return false;
        }
        if (!rootInfo.exists())
        {
            // Already gone: the caller can clean up the stale recent entry.
            return true;
        }
        if (!rootInfo.isDir())
        {
            setError(error, QStringLiteral("Not a project folder: %1")
                            .arg(QDir::toNativeSeparators(root)));
            return false;
        }
        const QString canonicalRoot = canonicalPath(root);
        if (canonicalRoot.isEmpty())
        {
            setError(error, QStringLiteral("Could not resolve the project folder: %1")
                            .arg(QDir::toNativeSeparators(root)));
            return false;
        }
        if (isProtectedFolder(canonicalRoot))
        {
            setError(error, QStringLiteral("Refusing to delete a protected folder: %1")
                            .arg(QDir::toNativeSeparators(root)));
            return false;
        }
        if (!QFileInfo::exists(QDir(root).filePath(QLatin1String(kManifestName))))
        {
            // A parent folder that merely contains projects (or a stale recents
            // entry pointing at an ordinary folder) is never deleted.
            setError(error, QStringLiteral("project.vstg.json not found in %1")
                            .arg(QDir::toNativeSeparators(root)));
            return false;
        }
        if (!removeFolderTree(canonicalRoot, root))
        {
            setError(error, QStringLiteral(
                            "Could not delete the project folder (it may be in use): %1")
                            .arg(QDir::toNativeSeparators(root)));
            return false;
        }
        return true;
    }
} // namespace vstg::designer
