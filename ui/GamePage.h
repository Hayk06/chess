//
// Created by Hayk Derdzyan on 30.09.26.
//

#ifndef CHESS_GAMEPAGE_H
#define CHESS_GAMEPAGE_H
#include <QElapsedTimer>
#include <QWidget>
#include <QKeyEvent>
#include <memory>

#include "GameView.h"
#include "MoveList.h"
#include "PlayerPanel.h"
#include "../game/Game.h"
#include "../game/Setup.h"
#include "../game/Side.h"
#include "../game/Timer.h"

class QLabel;
class QPushButton;
class QTimer;

class GamePage : public QWidget
{
    Q_OBJECT

public:
    explicit GamePage(QWidget* parent = nullptr);

    void startGame(Side side, Timer timer, Setup setup = Setup::STANDARD);
    void resumeGame(std::unique_ptr<Game> loaded);

signals:
    void rematchRequested();
    void menuRequested();

protected:
    void keyPressEvent(QKeyEvent* event) override;

private:
    void onBoardChanged();
    void showPosition(int index);
    void stepPosition(int delta);
    void goLive();
    void updateNavigation();
    void handlePendingPromotion();
    void refreshHistory();
    void refreshPanels();
    void onClockTick();
    void showResult();
    void onSave();

    GameView* gameView{};
    PlayerPanel* topPanel{};
    PlayerPanel* bottomPanel{};
    MoveList* moveList{};
    QPushButton* flipButton{};
    QPushButton* saveButton{};
    QPushButton* startButton{};
    QPushButton* backButton{};
    QPushButton* forwardButton{};
    QPushButton* liveButton{};
    QLabel* navigationLabel{};
    int viewIndex = -1;
    QTimer* clockTimer{};
    bool resultShown = false;

    Side lastSide{};
    Timer lastTimer = Timer::FIVE;
    std::string lastBackRank;
    QElapsedTimer sinceTick;

    Color topColor = Color::BLACK;
    Color bottomColor = Color::WHITE;

    std::unique_ptr<Game> game{};
};

#endif //CHESS_GAMEPAGE_H
