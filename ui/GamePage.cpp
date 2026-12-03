//
// Created by Hayk Derdzyan on 30.09.26.
//

#include "GamePage.h"
#include "GameOverDialog.h"
#include "PromotionDialog.h"
#include "../game/GameFile.h"
#include <QDir>
#include <QFileDialog>
#include <QMessageBox>
#include <QHBoxLayout>
#include <QPushButton>
#include <QVBoxLayout>
#include <QLabel>
#include <QTimer>
#include <algorithm>

namespace {

QString formatClock(const std::chrono::milliseconds remaining)
{
    const long long seconds = remaining.count() / 1000;
    return QString("%1:%2")
        .arg(seconds / 60, 2, 10, QChar('0'))
        .arg(seconds % 60, 2, 10, QChar('0'));
}

QString capturedGlyphs(const std::vector<PieceType>& captured)
{
    static const ushort solid[] = { 0, 0x265F, 0x265E, 0x265D, 0x265C, 0x265B, 0x265A };

    std::vector<PieceType> sorted = captured;
    std::sort(sorted.begin(), sorted.end(), [](const PieceType a, const PieceType b) {
        return static_cast<int>(a) < static_cast<int>(b);
    });

    QString text;
    for (const PieceType type : sorted) {
        const int index = static_cast<int>(type);
        if (index > 0 && index <= 6) {
            text += QChar(solid[index]);
        }
    }
    return text;
}

}

GamePage::GamePage(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(12, 10, 12, 10);
    layout->setSpacing(12);

    topPanel    = new PlayerPanel;
    gameView    = new GameView;
    bottomPanel = new PlayerPanel;
    moveList    = new MoveList;

    auto* boardColumn = new QVBoxLayout;
    boardColumn->setSpacing(8);
    boardColumn->addWidget(topPanel);
    boardColumn->addWidget(gameView, 1);
    boardColumn->addWidget(bottomPanel);

    flipButton = new QPushButton("Flip board");
    saveButton = new QPushButton("Save game");

    startButton   = new QPushButton(QString(QChar(0x25C0)) + QChar(0x25C0));
    backButton    = new QPushButton(QString(QChar(0x25C0)));
    forwardButton = new QPushButton(QString(QChar(0x25B6)));
    liveButton    = new QPushButton(QString(QChar(0x25B6)) + QChar(0x25B6));

    navigationLabel = new QLabel;
    navigationLabel->setAlignment(Qt::AlignCenter);

    auto* navigation = new QHBoxLayout;
    navigation->setSpacing(4);

    for (QPushButton* button : { startButton, backButton, forwardButton, liveButton }) {
        button->setFocusPolicy(Qt::NoFocus);
        button->setMaximumWidth(44);
        navigation->addWidget(button);
    }

    auto* sideColumn = new QVBoxLayout;
    sideColumn->setSpacing(8);
    sideColumn->addWidget(moveList, 1);
    sideColumn->addLayout(navigation);
    sideColumn->addWidget(navigationLabel);
    sideColumn->addWidget(flipButton);
    sideColumn->addWidget(saveButton);

    layout->addLayout(boardColumn, 1);
    layout->addLayout(sideColumn);

    connect(flipButton, &QPushButton::clicked,
            gameView, &GameView::toggleOrientation);

    connect(saveButton, &QPushButton::clicked, this, &GamePage::onSave);

    connect(startButton, &QPushButton::clicked, this, [this]() { showPosition(0); });
    connect(backButton, &QPushButton::clicked, this, [this]() { stepPosition(-1); });
    connect(forwardButton, &QPushButton::clicked, this, [this]() { stepPosition(1); });
    connect(liveButton, &QPushButton::clicked, this, &GamePage::goLive);

    connect(moveList, &MoveList::moveSelected, this, [this](const int index) {
        showPosition(index + 1);
    });

    connect(gameView, &GameView::previewExited, this, &GamePage::goLive);

    setFocusPolicy(Qt::StrongFocus);


    connect(gameView, &GameView::boardChanged,
            this, &GamePage::onBoardChanged);

    clockTimer = new QTimer(this);
    clockTimer->setInterval(100);
    connect(clockTimer, &QTimer::timeout, this, &GamePage::onClockTick);
}

void GamePage::startGame(const Side side, const Timer timer, const Setup setup)
{
    resumeGame(std::make_unique<Game>(side, timer, PieceType::KING, setup));
}

void GamePage::resumeGame(std::unique_ptr<Game> loaded)
{
    if (!loaded) {
        return;
    }

    game = std::move(loaded);

    const bool playingWhite = game->getSide().getColor() == Color::WHITE;

    bottomColor = playingWhite ? Color::WHITE : Color::BLACK;
    topColor    = playingWhite ? Color::BLACK : Color::WHITE;

    lastSide = game->getSide();
    lastTimer = game->getTimer();
    lastBackRank = game->getBackRank();
    resultShown = false;

    viewIndex = -1;

    gameView->setGame(game.get());
    refreshHistory();
    refreshPanels();
    updateNavigation();

    if (game->isTimed() && !game->isOver()) {
        sinceTick.start();
        clockTimer->start();
    } else {
        clockTimer->stop();
    }
}

void GamePage::onSave()
{
    if (!game) {
        return;
    }

    const bool running = clockTimer->isActive();
    if (running) {
        clockTimer->stop();
    }

    const QString path = QFileDialog::getSaveFileName(this, "Save game",
        QDir::homePath() + "/game.chess", "Chess games (*.chess)");

    if (!path.isEmpty() && !GameFile::save(*game, path.toStdString())) {
        QMessageBox::warning(this, "Save game", "Could not write " + path);
    }

    if (running) {
        sinceTick.restart();
        clockTimer->start();
    }
}

void GamePage::onClockTick()
{
    if (!game || game->isOver()) {
        clockTimer->stop();
        return;
    }

    if (game->getPendingPromotion().row >= 0) {
        sinceTick.restart();
        return;
    }

    game->tick(std::chrono::milliseconds(sinceTick.restart()));
    refreshPanels();

    if (game->isOver()) {
        clockTimer->stop();
        gameView->update();
        QTimer::singleShot(0, this, &GamePage::showResult);
    }
}

void GamePage::showResult()
{
    if (!game || resultShown) {
        return;
    }
    resultShown = true;

    const Color winner = game->getWinner();
    const QString side = winner == Color::WHITE ? "White" : "Black";

    QString title;
    QString detail;

    switch (game->getResult()) {
        case GameResult::Checkmate:
            title = "Checkmate";
            detail = QString("%1 wins").arg(side);
            break;
        case GameResult::Stalemate:
            title = "Stalemate";
            detail = "The game is a draw";
            break;
        case GameResult::Timeout:
            title = "Time out";
            detail = QString("%1 wins on time").arg(side);
            break;
        default:
            resultShown = false;
            return;
    }

    GameOverDialog dialog(title, detail, this);
    dialog.exec();

    if (dialog.action() == GameOverDialog::Rematch) {
        resumeGame(std::make_unique<Game>(lastSide, lastTimer, PieceType::KING, lastBackRank));
    } else {
        emit menuRequested();
    }
}

void GamePage::showPosition(const int index)
{
    if (!game) {
        return;
    }

    const int count = game->positionCount();
    if (count == 0) {
        return;
    }

    const int target = qBound(0, index, count - 1);

    viewIndex = target == count - 1 ? -1 : target;
    gameView->setPreview(viewIndex < 0 ? nullptr : &game->getPosition(target));

    updateNavigation();
}

void GamePage::stepPosition(const int delta)
{
    if (!game) {
        return;
    }

    const int current = viewIndex < 0 ? game->positionCount() - 1 : viewIndex;
    showPosition(current + delta);
}

void GamePage::goLive()
{
    if (game) {
        showPosition(game->positionCount() - 1);
    }
}

void GamePage::updateNavigation()
{
    if (!game) {
        return;
    }

    const int count = game->positionCount();
    const int current = viewIndex < 0 ? count - 1 : viewIndex;

    startButton->setEnabled(current > 0);
    backButton->setEnabled(current > 0);
    forwardButton->setEnabled(current < count - 1);
    liveButton->setEnabled(current < count - 1);

    navigationLabel->setText(viewIndex < 0
        ? QString("Live")
        : QString("Reviewing move %1 of %2").arg(current).arg(count - 1));

    moveList->highlight(current - 1);
}

void GamePage::keyPressEvent(QKeyEvent* event)
{
    switch (event->key()) {
        case Qt::Key_Left:  stepPosition(-1); return;
        case Qt::Key_Right: stepPosition(1);  return;
        case Qt::Key_Home:  showPosition(0);  return;
        case Qt::Key_End:   goLive();         return;
        default: break;
    }

    QWidget::keyPressEvent(event);
}

void GamePage::onBoardChanged()
{
    if (game && game->getPendingPromotion().row >= 0) {
        QTimer::singleShot(0, this, &GamePage::handlePendingPromotion);
        return;
    }

    refreshHistory();
    refreshPanels();
    goLive();

    if (game && game->isOver()) {
        clockTimer->stop();
        QTimer::singleShot(0, this, &GamePage::showResult);
    }
}

void GamePage::handlePendingPromotion()
{
    if (!game) {
        return;
    }

    const Position square = game->getPendingPromotion();
    if (square.row < 0) {
        return;
    }

    const Piece* pawn = game->getBoard().squares[square.row][square.col].piece.get();
    const Color color = pawn ? pawn->color : Color::WHITE;

    PromotionDialog dialog(color, this);
    dialog.exec();

    game->completePromotion(dialog.chosen());

    gameView->update();
    refreshHistory();
    refreshPanels();
    goLive();
}

void GamePage::refreshHistory()
{
    if (game) {
        moveList->setHistory(game->getHistory());
    }
}

void GamePage::refreshPanels()
{
    if (!game) {
        return;
    }

    const Side& top = game->getPlayer(topColor);
    const Side& bottom = game->getPlayer(bottomColor);

    const bool timed = game->isTimed();

    topPanel->setClock(timed ? formatClock(top.getRemaining()) : QString("--:--"));
    bottomPanel->setClock(timed ? formatClock(bottom.getRemaining()) : QString("--:--"));

    const int lead = top.get_captured_points() - bottom.get_captured_points();

    topPanel->setCaptured(capturedGlyphs(top.getCaptured()), lead > 0 ? lead : 0);
    bottomPanel->setCaptured(capturedGlyphs(bottom.getCaptured()), lead < 0 ? -lead : 0);
}
