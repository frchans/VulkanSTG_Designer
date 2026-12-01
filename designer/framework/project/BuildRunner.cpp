#include "framework/project/BuildRunner.hpp"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QStandardPaths>

#include "framework/project/Project.hpp"
#include "framework/settings/EditorSettings.hpp"

namespace vstg::designer
{
    namespace
    {
        QStringList candidateBinDirectories()
        {
            return {
                QStringLiteral("/opt/homebrew/bin"),
                QStringLiteral("/usr/local/bin"),
                QStringLiteral("/opt/local/bin"),
                QStringLiteral("/usr/bin"),
                QStringLiteral("/bin"),
            };
        }

        bool isExecutableFile(const QFileInfo &info)
        {
            if (!info.isFile() || !info.isExecutable()) return false;
            const QString name = info.fileName();
            if (name.endsWith(QStringLiteral(".dylib")) || name.endsWith(QStringLiteral(".so")) ||
                name.endsWith(QStringLiteral(".a")) || name.endsWith(QStringLiteral(".cmake")) ||
                name.endsWith(QStringLiteral(".json")) || name.endsWith(QStringLiteral(".txt"))) { return false; }
            if (info.path().contains(QStringLiteral("CMakeFiles/"))) return false;
            return true;
        }
    } // namespace

    BuildRunner::BuildRunner(QObject *parent) : QObject(parent)
    {
        process_.setProcessChannelMode(QProcess::MergedChannels);
        QObject::connect(&process_, &QProcess::readyReadStandardOutput, this, [this]()
        {
            appendLog(QString::fromLocal8Bit(process_.readAllStandardOutput()));
        });
        QObject::connect(&process_, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                         this, &BuildRunner::handleFinished);
        QObject::connect(&process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error)
        {
            if (error == QProcess::FailedToStart)
            {
                appendLog(QStringLiteral("[error] failed to start: %1").arg(process_.program()));
                setState(State::Failed);
                emit buildFinished(false, tr("Could not start the build tool."));
            }
        });
    }

    BuildRunner::~BuildRunner()
    {
        if (process_.state() != QProcess::NotRunning)
        {
            process_.kill();
            process_.waitForFinished(1500);
        }
    }

    QStringList BuildRunner::buildEnvironmentPath() const
    {
        QStringList paths = QProcessEnvironment::systemEnvironment().value(QStringLiteral("PATH"))
                .split(QLatin1Char(':'), Qt::SkipEmptyParts);
        for (const QString &candidate: candidateBinDirectories())
        {
            if (QDir(candidate).exists() && !paths.contains(candidate)) { paths.append(candidate); }
        }
        return paths;
    }

    QString BuildRunner::findTool(const QString &name) const
    {
        for (const QString &directory: buildEnvironmentPath())
        {
            const QString candidate = QDir(directory).filePath(name);
            if (QFileInfo(candidate).isExecutable()) { return candidate; }
        }
        return {};
    }

    QString BuildRunner::buildDirectory() const
    {
        if (project_ == nullptr || !project_->isOpen()) return {};
        const QString preset = preset_.isEmpty() ? QStringLiteral("RelWithDebInfo") : preset_;
        return QDir(project_->buildPath()).filePath(preset);
    }

    void BuildRunner::startBuild()
    {
        if (project_ == nullptr || !project_->isOpen())
        {
            emit buildFinished(false, tr("Open a project first."));
            return;
        }
        if (running())
        {
            emit buildFinished(false, tr("A build is already running."));
            return;
        }
        preset_ = QStringLiteral("RelWithDebInfo");
        log_.clear();
        runningGame_ = false;
        beginConfigure();
    }

    void BuildRunner::beginConfigure()
    {
        const QString cmake = findTool(QStringLiteral("cmake"));
        if (cmake.isEmpty())
        {
            appendLog(tr("[error] cmake was not found. Install CMake (e.g. brew install cmake)."));
            setState(State::Failed);
            emit buildFinished(false, tr("cmake not found"));
            return;
        }
        const QString ninja = findTool(QStringLiteral("ninja"));
        const QString buildDir = buildDirectory();
        QDir().mkpath(buildDir);

        QStringList arguments = {
            QStringLiteral("-S"), project_->rootPath(), QStringLiteral("-B"),
            buildDir, QStringLiteral("-DCMAKE_BUILD_TYPE=") + preset_,
            QStringLiteral("-DVSTG_ENGINE_DIR=") + project_->engineSourcePath(),
            QStringLiteral("-DVSTG_BUILD_TESTS=OFF"),
            QStringLiteral("-DVSTG_BUILD_EXAMPLES=OFF"),
            QStringLiteral("-DVSTG_BUILD_GLFW_BACKEND=ON")
        };
        if (!ninja.isEmpty()) { arguments << QStringLiteral("-G") << QStringLiteral("Ninja"); }
        appendLog(QStringLiteral("$ cmake %1\n").arg(arguments.join(QLatin1Char(' '))));
        setState(State::Configuring);
        process_.setWorkingDirectory(project_->rootPath());
        process_.start(cmake, arguments);
    }

    void BuildRunner::beginBuild()
    {
        const QString cmake = findTool(QStringLiteral("cmake"));
        if (cmake.isEmpty())
        {
            setState(State::Failed);
            emit buildFinished(false, tr("cmake not found"));
            return;
        }
        QStringList arguments = {
            QStringLiteral("--build"), buildDirectory(), QStringLiteral("--config"),
            preset_
        };
        arguments << QStringLiteral("--parallel");
        const int jobs = project_ != nullptr ? 8 : 8;
        arguments << QString::number(jobs);
        appendLog(QStringLiteral("$ cmake %1\n").arg(arguments.join(QLatin1Char(' '))));
        setState(State::Building);
        process_.setWorkingDirectory(project_->rootPath());
        process_.start(cmake, arguments);
    }

    void BuildRunner::handleFinished(int exitCode, QProcess::ExitStatus status)
    {
        appendLog(process_.readAllStandardOutput());
        const bool success = status == QProcess::NormalExit && exitCode == 0;
        if (!success)
        {
            if (runningGame_)
            {
                runningGame_ = false;
                setState(State::Idle);
                return;
            }
            setState(State::Failed);
            emit buildFinished(false, tr("Build failed with exit code %1.").arg(exitCode));
            return;
        }
        switch (state_)
        {
            case State::Configuring:
                beginBuild();
                return;
            case State::Building:
            {
                const QString executable = findExecutable();
                setState(State::Idle);
                emit buildFinished(true, executable.isEmpty()
                                             ? tr("Build finished.")
                                             : tr("Build finished: %1").arg(executable));
                break;
            }
            case State::Running:
                runningGame_ = false;
                setState(State::Idle);
                break;
            default:
                setState(State::Idle);
                break;
        }
    }

    void BuildRunner::startRun()
    {
        if (running())
        {
            emit buildFinished(false, tr("A build is already running."));
            return;
        }
        const QString executable = findExecutable();
        if (executable.isEmpty())
        {
            startBuild();
            return;
        }
        appendLog(tr("$ %1\n").arg(executable));
        runningGame_ = true;
        setState(State::Running);
        process_.setWorkingDirectory(project_->contentRootPath());
        process_.start(executable, {});
    }

    void BuildRunner::startClean()
    {
        if (running()) return;
        const QString directory = buildDirectory();
        if (directory.isEmpty()) return;
        QDir(directory).removeRecursively();
        appendLog(tr("Removed %1\n").arg(directory));
        emit buildFinished(true, tr("Build directory removed."));
    }

    void BuildRunner::cancel()
    {
        if (process_.state() != QProcess::NotRunning)
        {
            process_.kill();
            process_.waitForFinished(1500);
        }
        setState(State::Idle);
    }

    QString BuildRunner::executablePath() const { return findExecutable(); }

    QString BuildRunner::findExecutable() const
    {
        const QString directory = buildDirectory();
        if (directory.isEmpty() || !QFileInfo::exists(directory)) { return {}; }
        QStringList executables;
        QDirIterator it(directory, QDir::Files | QDir::Executable, QDirIterator::Subdirectories);
        while (it.hasNext())
        {
            const QFileInfo info(it.next());
            if (isExecutableFile(info)) { executables << info.absoluteFilePath(); }
        }
        if (executables.isEmpty()) return {};
        // Prefer the game binary next to the build root, then the shortest path.
        std::sort(executables.begin(), executables.end(),
                  [](const QString &a, const QString &b) { return a.size() < b.size(); });
        return executables.first();
    }

    void BuildRunner::appendLog(const QString &text)
    {
        if (text.isEmpty()) return;
        log_ += text;
        emit logAppended(text);
    }

    void BuildRunner::setState(State state)
    {
        state_ = state;
        emit stateChanged(static_cast<int>(state));
    }

    void BuildRunner::resetProcess() { process_.close(); }
} // namespace vstg::designer
