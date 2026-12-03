//
// Created by Hayk Derdzyan on 15.09.26.
//

#include "MoveList.h"
#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QVBoxLayout>

MoveList::MoveList(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    auto* title = new QLabel("Moves");
    QFont titleFont = title->font();
    titleFont.setBold(true);
    title->setFont(titleFont);

    table = new QTableWidget(0, 2);
    table->setHorizontalHeaderLabels({ "White", "Black" });
    table->verticalHeader()->setDefaultSectionSize(22);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setSelectionBehavior(QAbstractItemView::SelectItems);
    table->setFocusPolicy(Qt::NoFocus);

    connect(table, &QTableWidget::cellClicked, this, [this](const int row, const int col) {
        if (table->item(row, col)) {
            emit moveSelected(row * 2 + col);
        }
    });

    layout->addWidget(title);
    layout->addWidget(table, 1);
}

QSize MoveList::sizeHint() const
{
    return { 190, 400 };
}

void MoveList::clear()
{
    table->setRowCount(0);
}

void MoveList::highlight(const int index)
{
    if (index < 0 || index >= table->rowCount() * 2) {
        table->clearSelection();
        table->setCurrentCell(-1, -1);
        return;
    }

    const int row = index / 2;
    const int col = index % 2;

    if (table->item(row, col)) {
        table->setCurrentCell(row, col);
        table->scrollToItem(table->item(row, col));
    }
}

QString MoveList::describe(const MoveHistory& move)
{
    static const char* letters = " NBRQK";

    if (move.castle != CastleSide::NONE) {
        QString castling = move.castle == CastleSide::KING ? "O-O" : "O-O-O";
        if (move.givesCheck) {
            castling += QChar('+');
        }
        return castling;
    }

    QString text;
    if (move.movedType != PieceType::PAWN && move.movedType != PieceType::NONE) {
        text += QChar(letters[static_cast<int>(move.movedType) - 1]);
    }

    text += QString::fromStdString(move.from);
    text += move.capturedType == PieceType::NONE ? QChar('-') : QChar('x');
    text += QString::fromStdString(move.to);

    if (move.promotedTo != PieceType::NONE) {
        text += QChar('=');
        text += QChar(letters[static_cast<int>(move.promotedTo) - 1]);
    }

    if (move.enPassant) {
        text += " e.p.";
    }

    if (move.givesCheck) {
        text += QChar('+');
    }

    return text;
}

void MoveList::setHistory(const std::vector<MoveHistory>& history)
{
    const int rows = static_cast<int>((history.size() + 1) / 2);
    table->setRowCount(rows);

    for (int i = 0; i < static_cast<int>(history.size()); ++i) {
        const int row = i / 2;
        const int col = i % 2;

        table->setItem(row, col, new QTableWidgetItem(describe(history[i])));
        table->setVerticalHeaderItem(row, new QTableWidgetItem(QString::number(row + 1)));
    }

    if (rows > 0) {
        table->scrollToBottom();
    }
}
