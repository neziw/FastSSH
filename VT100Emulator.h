#ifndef VT100EMULATOR_H
#define VT100EMULATOR_H

#include <QString>
#include <QByteArray>
#include <QVector>
#include <cstdint>

struct Cell {
    QChar ch = ' ';
    uint32_t fg = 7;   // indexed color (0-255) or truecolor (0x01RRGGBB)
    uint32_t bg = 0;   // indexed color (0-255) or truecolor (0x01RRGGBB)
    bool bold = false;
    bool reverse = false;
    bool fgDefault = true;
    bool bgDefault = true;
};

class VT100Emulator {
public:
    VT100Emulator(int cols = 120, int rows = 40);

    void processData(const QByteArray &data);
    QString toHtml() const;
    void resize(int cols, int rows);
    void clear();

    int cols() const { return m_cols; }
    int rows() const { return m_rows; }

    // Response data (e.g., cursor position report)
    QByteArray pendingResponse() const { return m_response; }
    void clearResponse() { m_response.clear(); }

private:
    int m_cols;
    int m_rows;
    int m_cursorRow = 0;
    int m_cursorCol = 0;
    int m_savedRow = 0;
    int m_savedCol = 0;

    // Current SGR attributes
    uint32_t m_currentFg = 7;
    uint32_t m_currentBg = 0;
    bool m_currentBold = false;
    bool m_currentReverse = false;
    bool m_currentFgDefault = true;
    bool m_currentBgDefault = true;

    // Scrolling region
    int m_scrollTop = 0;
    int m_scrollBottom = 0; // initialized to m_rows - 1

    // Screen buffer
    QVector<QVector<Cell>> m_screen;

    // Parser state
    enum class State {
        Normal,
        Escape,
        CSI,
        OSC,
        CharSet
    };
    State m_state = State::Normal;
    QString m_csiParams;
    QString m_oscData;

    // Response buffer
    QByteArray m_response;

    // Methods
    void putChar(QChar ch);
    void newLine();
    void carriageReturn();
    void backspace();
    void tab();
    void scrollUp();
    void scrollDown();

    void handleCSI(QChar finalChar);
    void handleSGR(const QVector<int> &params);
    QVector<int> parseCSIParams() const;

    void eraseDisplay(int mode);
    void eraseLine(int mode);
    void setCursorPosition(int row, int col);
    void moveCursorUp(int n);
    void moveCursorDown(int n);
    void moveCursorForward(int n);
    void moveCursorBack(int n);
    void insertLines(int n);
    void deleteLines(int n);
    void insertChars(int n);
    void deleteChars(int n);
    void eraseChars(int n);

    void ensureRowExists(int row);
    QString colorToHtml(uint32_t color, bool isFg, bool bold) const;

    // Alternate screen buffer (for apps like vim, less)
    QVector<QVector<Cell>> m_altScreen;
    int m_altCursorRow = 0;
    int m_altCursorCol = 0;
    bool m_useAltScreen = false;
    void switchToAltScreen();
    void switchToMainScreen();
};

#endif // VT100EMULATOR_H
