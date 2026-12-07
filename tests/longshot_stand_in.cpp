// Stands in for Longshot's builder in the window's tests, on every system. It answers a command with the file named
// for it in the folder KAEPORA_LONGSHOT_ANSWERS names, such as mod-installed.out for
// `mod --profile <folder> --output json installed`, and
// exits with the status in the .status file of that name, else 0. It writes each call to a file of its own in calls/
// there, as two window threads can call it at once: its arguments, then the bridge's switches as Play sets them.
#include <QDir>
#include <QFile>
#include <QStringList>
#include <QUuid>

int main(int argc, char** argv) {
    const QDir folder(qEnvironmentVariable("KAEPORA_LONGSHOT_ANSWERS"));
    QStringList call;
    QStringList command;
    for (int index = 1; index < argc; ++index) {
        const QString word = QString::fromLocal8Bit(argv[index]);
        call << word;
        if ((word == "--profile" || word == "--output") && index + 1 < argc) {
            call << QString::fromLocal8Bit(argv[++index]);
        } else if (command.size() < 2) {
            command << word;
        }
    }
    QFile calls(folder.filePath("calls/" + QUuid::createUuid().toString(QUuid::Id128)));
    if (!folder.mkpath("calls") || !calls.open(QIODevice::WriteOnly)) {
        return 1;
    }
    calls.write(QString("%1 HOS_CONTROL=%2 HOS_CONTROL_MEM=%3")
                    .arg(call.join(' '), qEnvironmentVariable("HOS_CONTROL"), qEnvironmentVariable("HOS_CONTROL_MEM"))
                    .toUtf8());
    QFile answer(folder.filePath(command.join('-') + ".out"));
    QFile out;
    if (answer.open(QIODevice::ReadOnly) && out.open(stdout, QIODevice::WriteOnly)) {
        out.write(answer.readAll());
    }
    QFile status(folder.filePath(command.join('-') + ".status"));
    return status.open(QIODevice::ReadOnly) ? status.readAll().trimmed().toInt() : 0;
}
