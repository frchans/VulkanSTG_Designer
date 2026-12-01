#pragma once

// =============================================================================
// BuildRunner — builds, runs and cleans a project's generated game runtime.
//
// The Designer embeds the engine and the toolchain, and a generated project is
// self-building: its root CMakeLists.txt accepts -DVSTG_ENGINE_DIR. The runner
// drives CMake in a QProcess (configure -> build), streams the log into the
// Designer's log dock and launches the produced executable.
// =============================================================================

#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>

namespace vstg::designer
{
    class Project;

    class BuildRunner : public QObject
    {
        Q_OBJECT

    public:
        enum class State { Idle, Configuring, Building, Running, Failed };

        explicit BuildRunner(QObject *parent = nullptr);

        ~BuildRunner() override;

        void setProject(Project *project) { project_ = project; }
        [[nodiscard]] Project *project() const { return project_; }

        void startBuild();

        void startRun();

        void startClean();

        void cancel();

        [[nodiscard]] bool running() const { return state_ != State::Idle; }
        [[nodiscard]] State state() const { return state_; }

        [[nodiscard]] QString buildDirectory() const;

        [[nodiscard]] QString lastLog() const { return log_; }

        [[nodiscard]] QString executablePath() const;

        signals:


        void logAppended(const QString &line);

        void stateChanged(int state);

        void buildFinished(bool success, const QString &summary);

        void runStarted(const QString &executable);

    private:
        void beginConfigure();

        void beginBuild();

        void handleFinished(int exitCode, QProcess::ExitStatus status);

        void appendLog(const QString &text);

        void setState(State state);

        void resetProcess();

        [[nodiscard]] QString findTool(const QString &name) const;

        [[nodiscard]] QString findExecutable() const;

        [[nodiscard]] QStringList buildEnvironmentPath() const;

        Project *project_{nullptr};
        QProcess process_{};
        State state_{State::Idle};
        QString preset_{QStringLiteral("RelWithDebInfo")};
        QString log_{};
        QString pendingError_{};
        bool runningGame_{false};
    };
} // namespace vstg::designer
