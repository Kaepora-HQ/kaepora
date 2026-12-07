#include <QSaveFile>
#include <QStringList>

int main(int argc, char** argv) {
    QStringList arguments;
    for (int index = 1; index < argc; ++index) {
        arguments << QString::fromLocal8Bit(argv[index]);
    }
    QStringList lines{ "arguments=" + arguments.join(' ') };
    for (const char* name : { "HOS_CONTROL", "HOS_CONTROL_MEM", "HOS_LOG_FILE", "HOOKSHOT_NO_UPDATE_CHECK" }) {
        lines << QString(name) + "=" + qEnvironmentVariable(name);
    }
    QSaveFile started("started.txt");
    const bool written =
        started.open(QIODevice::WriteOnly) && started.write(lines.join('\n').toUtf8()) >= 0 && started.commit();
    return written ? 0 : 1;
}
