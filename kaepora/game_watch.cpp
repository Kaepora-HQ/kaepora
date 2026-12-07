#include "game_watch.h"

#include <optional>

GameWatch::GameWatch(GameChannel channel, QString program, std::vector<SavedValue> values)
    : channel(std::move(channel)), program(std::move(program)), values(std::move(values)) {
}

GameWatch::~GameWatch() {
    stop.release();
    wait();
}

void GameWatch::run() {
    std::optional<std::vector<quint32>> last;
    do {
        try {
            GameValues game(channel, program);
            do {
                std::vector<quint32> read = game.read(values);
                if (read != last) {
                    last = std::move(read);
                    emit changed(*last);
                }
            } while (!stop.try_acquire_for(ReadPause));
            return;
        } catch (const NoSuchValue&) {
            last.reset();
            emit lacking();
        } catch (const GameUnreadable& failed) {
            last.reset();
            emit unreadable(QString::fromUtf8(failed.what()));
        }
    } while (!stop.try_acquire_for(RetryPause));
}
