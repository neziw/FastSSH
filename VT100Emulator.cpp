#include "VT100Emulator.h"

VT100Emulator::VT100Emulator(int cols, int rows)
    : m_cols(cols), m_rows(rows), m_scrollBottom(rows - 1) {
    m_screen.resize(rows);
    for (auto &row : m_screen) {
        row.resize(cols);
    }
}

void VT100Emulator::processData(const QByteArray &data) {
    for (int i = 0; i < data.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(data[i]);

        switch (m_state) {
        case State::Normal:
            if (c == '\033') {
                m_state = State::Escape;
            } else if (c == '\r') {
                carriageReturn();
            } else if (c == '\n') {
                newLine();
            } else if (c == '\b') {
                backspace();
            } else if (c == '\t') {
                tab();
            } else if (c == '\x07') {
                // BEL — ignore
            } else if (c >= 32 || c >= 128) {
                // Handle UTF-8 multi-byte sequences
                if (c >= 0xC0 && c <= 0xFD) {
                    // Start of multi-byte UTF-8
                    QByteArray utf8bytes;
                    utf8bytes.append(static_cast<char>(c));
                    int extraBytes = 0;
                    if ((c & 0xE0) == 0xC0) extraBytes = 1;
                    else if ((c & 0xF0) == 0xE0) extraBytes = 2;
                    else if ((c & 0xF8) == 0xF0) extraBytes = 3;
                    else if ((c & 0xFC) == 0xF8) extraBytes = 4;
                    else if ((c & 0xFE) == 0xFC) extraBytes = 5;

                    for (int j = 0; j < extraBytes && i + 1 < data.size(); ++j) {
                        ++i;
                        utf8bytes.append(data[i]);
                    }

                    QString decoded = QString::fromUtf8(utf8bytes);
                    for (const QChar &ch : decoded) {
                        putChar(ch);
                    }
                } else if (c >= 32) {
                    putChar(QChar(c));
                }
            }
            break;

        case State::Escape:
            if (c == '[') {
                m_state = State::CSI;
                m_csiParams.clear();
            } else if (c == ']') {
                m_state = State::OSC;
                m_oscData.clear();
            } else if (c == '(' || c == ')') {
                m_state = State::CharSet;
            } else if (c == '7') {
                // Save cursor
                m_savedRow = m_cursorRow;
                m_savedCol = m_cursorCol;
                m_state = State::Normal;
            } else if (c == '8') {
                // Restore cursor
                m_cursorRow = m_savedRow;
                m_cursorCol = m_savedCol;
                m_state = State::Normal;
            } else if (c == 'D') {
                // Index — move cursor down, scroll if needed
                newLine();
                m_state = State::Normal;
            } else if (c == 'M') {
                // Reverse index — move cursor up, scroll if needed
                if (m_cursorRow == m_scrollTop) {
                    scrollDown();
                } else if (m_cursorRow > 0) {
                    --m_cursorRow;
                }
                m_state = State::Normal;
            } else if (c == 'E') {
                // Next line
                carriageReturn();
                newLine();
                m_state = State::Normal;
            } else if (c == 'c') {
                // Full reset
                clear();
                m_state = State::Normal;
            } else {
                // Unknown escape — ignore
                m_state = State::Normal;
            }
            break;

        case State::CSI:
            if ((c >= '0' && c <= '9') || c == ';' || c == '?' || c == '>' || c == '!' || c == ' ') {
                m_csiParams += QChar(c);
            } else {
                // Final character
                handleCSI(QChar(c));
                m_state = State::Normal;
            }
            break;

        case State::OSC:
            if (c == '\x07') {
                // BEL terminates OSC
                m_state = State::Normal;
            } else if (c == '\033') {
                // Check for ST (ESC \)
                if (i + 1 < data.size() && data[i + 1] == '\\') {
                    ++i;
                    m_state = State::Normal;
                }
            } else {
                m_oscData += QChar(c);
            }
            break;

        case State::CharSet:
            // Skip one more byte (the charset designator)
            m_state = State::Normal;
            break;
        }
    }
}

void VT100Emulator::putChar(QChar ch) {
    if (m_cursorCol >= m_cols) {
        carriageReturn();
        newLine();
    }
    ensureRowExists(m_cursorRow);

    Cell &cell = m_screen[m_cursorRow][m_cursorCol];
    cell.ch = ch;
    cell.fg = m_currentFg;
    cell.bg = m_currentBg;
    cell.bold = m_currentBold;
    cell.reverse = m_currentReverse;
    cell.fgDefault = m_currentFgDefault;
    cell.bgDefault = m_currentBgDefault;

    ++m_cursorCol;
}

void VT100Emulator::newLine() {
    if (m_cursorRow == m_scrollBottom) {
        scrollUp();
    } else if (m_cursorRow < m_rows - 1) {
        ++m_cursorRow;
    }
}

void VT100Emulator::carriageReturn() {
    m_cursorCol = 0;
}

void VT100Emulator::backspace() {
    if (m_cursorCol > 0) {
        --m_cursorCol;
    }
}

void VT100Emulator::tab() {
    int nextTab = ((m_cursorCol / 8) + 1) * 8;
    if (nextTab >= m_cols) nextTab = m_cols - 1;
    m_cursorCol = nextTab;
}

void VT100Emulator::scrollUp() {
    // Remove top line of scroll region, add blank line at bottom
    m_screen.remove(m_scrollTop);

    QVector<Cell> blankRow(m_cols);
    m_screen.insert(m_scrollBottom, blankRow);
}

void VT100Emulator::scrollDown() {
    // Remove bottom line of scroll region, add blank line at top
    m_screen.remove(m_scrollBottom);

    QVector<Cell> blankRow(m_cols);
    m_screen.insert(m_scrollTop, blankRow);
}

QVector<int> VT100Emulator::parseCSIParams() const {
    QVector<int> params;
    // Remove leading '?' or '>' modifiers
    QString cleaned = m_csiParams;
    if (!cleaned.isEmpty() && (cleaned[0] == '?' || cleaned[0] == '>' || cleaned[0] == '!')) {
        cleaned = cleaned.mid(1);
    }
    // Remove trailing space
    cleaned = cleaned.trimmed();

    if (cleaned.isEmpty()) {
        return params;
    }

    QStringList parts = cleaned.split(';');
    for (const auto &p : parts) {
        bool ok;
        int val = p.toInt(&ok);
        params.append(ok ? val : 0);
    }
    return params;
}

void VT100Emulator::handleCSI(QChar finalChar) {
    QVector<int> params = parseCSIParams();
    bool isPrivate = !m_csiParams.isEmpty() && m_csiParams[0] == '?';

    switch (finalChar.unicode()) {
    case 'A': // Cursor Up
        moveCursorUp(params.isEmpty() ? 1 : qMax(1, params[0]));
        break;
    case 'B': // Cursor Down
        moveCursorDown(params.isEmpty() ? 1 : qMax(1, params[0]));
        break;
    case 'C': // Cursor Forward
        moveCursorForward(params.isEmpty() ? 1 : qMax(1, params[0]));
        break;
    case 'D': // Cursor Back
        moveCursorBack(params.isEmpty() ? 1 : qMax(1, params[0]));
        break;
    case 'E': // Cursor Next Line
    {
        int n = params.isEmpty() ? 1 : qMax(1, params[0]);
        moveCursorDown(n);
        m_cursorCol = 0;
        break;
    }
    case 'F': // Cursor Previous Line
    {
        int n = params.isEmpty() ? 1 : qMax(1, params[0]);
        moveCursorUp(n);
        m_cursorCol = 0;
        break;
    }
    case 'G': // Cursor Horizontal Absolute
    {
        int col = params.isEmpty() ? 1 : params[0];
        m_cursorCol = qBound(0, col - 1, m_cols - 1);
        break;
    }
    case 'H': // Cursor Position
    case 'f': // Horizontal Vertical Position
    {
        int row = (params.size() >= 1 && params[0] > 0) ? params[0] : 1;
        int col = (params.size() >= 2 && params[1] > 0) ? params[1] : 1;
        setCursorPosition(row - 1, col - 1);
        break;
    }
    case 'J': // Erase in Display
        eraseDisplay(params.isEmpty() ? 0 : params[0]);
        break;
    case 'K': // Erase in Line
        eraseLine(params.isEmpty() ? 0 : params[0]);
        break;
    case 'L': // Insert Lines
        insertLines(params.isEmpty() ? 1 : qMax(1, params[0]));
        break;
    case 'M': // Delete Lines
        deleteLines(params.isEmpty() ? 1 : qMax(1, params[0]));
        break;
    case 'P': // Delete Characters
        deleteChars(params.isEmpty() ? 1 : qMax(1, params[0]));
        break;
    case '@': // Insert Characters
        insertChars(params.isEmpty() ? 1 : qMax(1, params[0]));
        break;
    case 'X': // Erase Characters
        eraseChars(params.isEmpty() ? 1 : qMax(1, params[0]));
        break;
    case 'S': // Scroll Up
    {
        int n = params.isEmpty() ? 1 : qMax(1, params[0]);
        for (int i = 0; i < n; ++i) scrollUp();
        break;
    }
    case 'T': // Scroll Down
    {
        int n = params.isEmpty() ? 1 : qMax(1, params[0]);
        for (int i = 0; i < n; ++i) scrollDown();
        break;
    }
    case 'd': // Cursor Row Absolute
    {
        int row = params.isEmpty() ? 1 : params[0];
        m_cursorRow = qBound(0, row - 1, m_rows - 1);
        break;
    }
    case 'm': // SGR — Select Graphic Rendition
        if (params.isEmpty()) {
            params.append(0);
        }
        handleSGR(params);
        break;
    case 'r': // Set Scrolling Region
    {
        int top = (params.size() >= 1 && params[0] > 0) ? params[0] - 1 : 0;
        int bot = (params.size() >= 2 && params[1] > 0) ? params[1] - 1 : m_rows - 1;
        m_scrollTop = qBound(0, top, m_rows - 1);
        m_scrollBottom = qBound(0, bot, m_rows - 1);
        if (m_scrollTop > m_scrollBottom) {
            m_scrollTop = 0;
            m_scrollBottom = m_rows - 1;
        }
        m_cursorRow = 0;
        m_cursorCol = 0;
        break;
    }
    case 'h': // Set Mode
        if (isPrivate) {
            if (params.contains(1049) || params.contains(47) || params.contains(1047)) {
                switchToAltScreen();
            }
            // ?25h = show cursor — we don't handle cursor visibility
        }
        break;
    case 'l': // Reset Mode
        if (isPrivate) {
            if (params.contains(1049) || params.contains(47) || params.contains(1047)) {
                switchToMainScreen();
            }
        }
        break;
    case 'n': // Device Status Report
        if (!params.isEmpty() && params[0] == 6) {
            // Report cursor position
            m_response = QString("\033[%1;%2R").arg(m_cursorRow + 1).arg(m_cursorCol + 1).toUtf8();
        }
        break;
    case 's': // Save cursor position
        m_savedRow = m_cursorRow;
        m_savedCol = m_cursorCol;
        break;
    case 'u': // Restore cursor position
        m_cursorRow = m_savedRow;
        m_cursorCol = m_savedCol;
        break;
    case 'c': // Device Attributes
        m_response = "\033[?1;2c"; // VT100 with AVO
        break;
    default:
        // Unknown CSI — ignore
        break;
    }
}

void VT100Emulator::handleSGR(const QVector<int> &params) {
    for (int i = 0; i < params.size(); ++i) {
        int p = params[i];

        if (p == 0) {
            // Reset
            m_currentFg = 7;
            m_currentBg = 0;
            m_currentBold = false;
            m_currentReverse = false;
            m_currentFgDefault = true;
            m_currentBgDefault = true;
        } else if (p == 1) {
            m_currentBold = true;
        } else if (p == 7) {
            m_currentReverse = true;
        } else if (p == 27) {
            m_currentReverse = false;
        } else if (p == 22) {
            m_currentBold = false;
        } else if (p == 2 || p == 3 || p == 4 || p == 5 || p == 8 || p == 9) {
            // Dim, italic, underline, blink, hidden, strikethrough — ignore for now
        } else if (p >= 30 && p <= 37) {
            m_currentFg = p - 30;
            m_currentFgDefault = false;
        } else if (p == 38) {
            // Extended foreground
            if (i + 1 < params.size()) {
                if (params[i + 1] == 5 && i + 2 < params.size()) {
                    // 256-color: 38;5;n
                    m_currentFg = params[i + 2];
                    m_currentFgDefault = false;
                    i += 2;
                } else if (params[i + 1] == 2 && i + 4 < params.size()) {
                    // 24-bit: 38;2;r;g;b
                    int r = params[i + 2], g = params[i + 3], b = params[i + 4];
                    m_currentFg = 0x01000000u | (static_cast<uint32_t>(r & 0xFF) << 16) | (static_cast<uint32_t>(g & 0xFF) << 8) | (b & 0xFF);
                    m_currentFgDefault = false;
                    i += 4;
                }
            }
        } else if (p == 39) {
            m_currentFg = 7;
            m_currentFgDefault = true;
        } else if (p >= 40 && p <= 47) {
            m_currentBg = p - 40;
            m_currentBgDefault = false;
        } else if (p == 48) {
            // Extended background
            if (i + 1 < params.size()) {
                if (params[i + 1] == 5 && i + 2 < params.size()) {
                    m_currentBg = params[i + 2];
                    m_currentBgDefault = false;
                    i += 2;
                } else if (params[i + 1] == 2 && i + 4 < params.size()) {
                    // 24-bit: 48;2;r;g;b
                    int r = params[i + 2], g = params[i + 3], b = params[i + 4];
                    m_currentBg = 0x01000000u | (static_cast<uint32_t>(r & 0xFF) << 16) | (static_cast<uint32_t>(g & 0xFF) << 8) | (b & 0xFF);
                    m_currentBgDefault = false;
                    i += 4;
                }
            }
        } else if (p == 49) {
            m_currentBg = 0;
            m_currentBgDefault = true;
        } else if (p >= 90 && p <= 97) {
            // Bright foreground colors
            m_currentFg = p - 90 + 8;
            m_currentFgDefault = false;
        } else if (p >= 100 && p <= 107) {
            // Bright background colors
            m_currentBg = p - 100 + 8;
            m_currentBgDefault = false;
        }
    }
}

void VT100Emulator::eraseDisplay(int mode) {
    ensureRowExists(m_cursorRow);
    switch (mode) {
    case 0: // Erase below (cursor to end)
        // Erase rest of current line
        for (int c = m_cursorCol; c < m_cols; ++c) {
            m_screen[m_cursorRow][c] = Cell();
        }
        // Erase all lines below
        for (int r = m_cursorRow + 1; r < m_rows; ++r) {
            for (int c = 0; c < m_cols; ++c) {
                m_screen[r][c] = Cell();
            }
        }
        break;
    case 1: // Erase above (start to cursor)
        for (int r = 0; r < m_cursorRow; ++r) {
            for (int c = 0; c < m_cols; ++c) {
                m_screen[r][c] = Cell();
            }
        }
        for (int c = 0; c <= m_cursorCol && c < m_cols; ++c) {
            m_screen[m_cursorRow][c] = Cell();
        }
        break;
    case 2: // Erase all
    case 3: // Erase all + scrollback
        for (int r = 0; r < m_rows; ++r) {
            for (int c = 0; c < m_cols; ++c) {
                m_screen[r][c] = Cell();
            }
        }
        if (mode == 2) {
            m_cursorRow = 0;
            m_cursorCol = 0;
        }
        break;
    }
}

void VT100Emulator::eraseLine(int mode) {
    ensureRowExists(m_cursorRow);
    switch (mode) {
    case 0: // Erase to right
        for (int c = m_cursorCol; c < m_cols; ++c) {
            m_screen[m_cursorRow][c] = Cell();
        }
        break;
    case 1: // Erase to left
        for (int c = 0; c <= m_cursorCol && c < m_cols; ++c) {
            m_screen[m_cursorRow][c] = Cell();
        }
        break;
    case 2: // Erase entire line
        for (int c = 0; c < m_cols; ++c) {
            m_screen[m_cursorRow][c] = Cell();
        }
        break;
    }
}

void VT100Emulator::setCursorPosition(int row, int col) {
    m_cursorRow = qBound(0, row, m_rows - 1);
    m_cursorCol = qBound(0, col, m_cols - 1);
}

void VT100Emulator::moveCursorUp(int n) {
    m_cursorRow = qMax(m_scrollTop, m_cursorRow - n);
}

void VT100Emulator::moveCursorDown(int n) {
    m_cursorRow = qMin(m_scrollBottom, m_cursorRow + n);
}

void VT100Emulator::moveCursorForward(int n) {
    m_cursorCol = qMin(m_cols - 1, m_cursorCol + n);
}

void VT100Emulator::moveCursorBack(int n) {
    m_cursorCol = qMax(0, m_cursorCol - n);
}

void VT100Emulator::insertLines(int n) {
    for (int i = 0; i < n; ++i) {
        if (m_scrollBottom < m_screen.size()) {
            m_screen.remove(m_scrollBottom);
        }
        QVector<Cell> blankRow(m_cols);
        m_screen.insert(m_cursorRow, blankRow);
    }
}

void VT100Emulator::deleteLines(int n) {
    for (int i = 0; i < n; ++i) {
        if (m_cursorRow < m_screen.size()) {
            m_screen.remove(m_cursorRow);
        }
        QVector<Cell> blankRow(m_cols);
        if (m_scrollBottom < m_screen.size()) {
            m_screen.insert(m_scrollBottom, blankRow);
        } else {
            m_screen.append(blankRow);
        }
    }
}

void VT100Emulator::insertChars(int n) {
    ensureRowExists(m_cursorRow);
    auto &row = m_screen[m_cursorRow];
    for (int i = 0; i < n; ++i) {
        if (row.size() >= m_cols) {
            row.removeLast();
        }
        row.insert(m_cursorCol, Cell());
    }
}

void VT100Emulator::deleteChars(int n) {
    ensureRowExists(m_cursorRow);
    auto &row = m_screen[m_cursorRow];
    for (int i = 0; i < n && m_cursorCol < row.size(); ++i) {
        row.remove(m_cursorCol);
        row.append(Cell());
    }
}

void VT100Emulator::eraseChars(int n) {
    ensureRowExists(m_cursorRow);
    for (int i = 0; i < n && m_cursorCol + i < m_cols; ++i) {
        m_screen[m_cursorRow][m_cursorCol + i] = Cell();
    }
}

void VT100Emulator::ensureRowExists(int row) {
    while (m_screen.size() <= row) {
        m_screen.append(QVector<Cell>(m_cols));
    }
    if (row < m_screen.size() && m_screen[row].size() < m_cols) {
        m_screen[row].resize(m_cols);
    }
}

void VT100Emulator::resize(int cols, int rows) {
    if (cols == m_cols && rows == m_rows) return;

    int oldRows = m_rows;
    m_cols = cols;
    m_rows = rows;
    m_scrollBottom = rows - 1;
    m_scrollTop = 0;

    // Resize existing rows
    m_screen.resize(rows);
    for (auto &row : m_screen) {
        row.resize(cols);
    }

    // Alt screen too
    m_altScreen.resize(rows);
    for (auto &row : m_altScreen) {
        row.resize(cols);
    }

    // Clamp cursor
    m_cursorRow = qBound(0, m_cursorRow, m_rows - 1);
    m_cursorCol = qBound(0, m_cursorCol, m_cols - 1);
}

void VT100Emulator::clear() {
    for (auto &row : m_screen) {
        row.fill(Cell(), m_cols);
    }
    m_cursorRow = 0;
    m_cursorCol = 0;
    m_scrollTop = 0;
    m_scrollBottom = m_rows - 1;
    m_currentFg = 7;
    m_currentBg = 0;
    m_currentBold = false;
    m_currentReverse = false;
    m_currentFgDefault = true;
    m_currentBgDefault = true;
    m_state = State::Normal;
}

QString VT100Emulator::colorToHtml(uint32_t color, bool isFg, bool bold) const {
    // Check for truecolor (24-bit RGB)
    if (color & 0x01000000u) {
        int r = (color >> 16) & 0xFF;
        int g = (color >> 8) & 0xFF;
        int b = color & 0xFF;
        return QString("#%1%2%3").arg(r, 2, 16, QChar('0')).arg(g, 2, 16, QChar('0')).arg(b, 2, 16, QChar('0'));
    }

    // Standard 16 colors
    static const char *normalColors[] = {
        "#282a36", // 0 black (dark terminal black)
        "#ff5555", // 1 red
        "#50fa7b", // 2 green
        "#f1fa8c", // 3 yellow
        "#6272a4", // 4 blue
        "#ff79c6", // 5 magenta
        "#8be9fd", // 6 cyan
        "#c0caf5", // 7 white  (default fg)
    };
    static const char *brightColors[] = {
        "#6272a4", // 8 bright black (gray)
        "#ff6e6e", // 9 bright red
        "#69ff94", // 10 bright green
        "#ffffa5", // 11 bright yellow
        "#d6acff", // 12 bright blue
        "#ff92df", // 13 bright magenta
        "#a4ffff", // 14 bright cyan
        "#ffffff", // 15 bright white
    };

    if (color < 8) {
        if (bold && isFg) {
            return brightColors[color];
        }
        return normalColors[color];
    } else if (color < 16) {
        return brightColors[color - 8];
    } else if (color < 232) {
        // 216-color cube (6x6x6)
        int idx = color - 16;
        int r = (idx / 36) * 51;
        int g = ((idx / 6) % 6) * 51;
        int b = (idx % 6) * 51;
        return QString("#%1%2%3").arg(r, 2, 16, QChar('0')).arg(g, 2, 16, QChar('0')).arg(b, 2, 16, QChar('0'));
    } else {
        // 24 grayscale values
        int gray = 8 + (color - 232) * 10;
        return QString("#%1%2%3").arg(gray, 2, 16, QChar('0')).arg(gray, 2, 16, QChar('0')).arg(gray, 2, 16, QChar('0'));
    }
}

QString VT100Emulator::toHtml() const {
    QString html;
    html.reserve(m_rows * m_cols * 10);
    html += "<pre style=\"margin:0; padding:8px; font-family:'JetBrains Mono','Monospace',monospace; font-size:11pt; line-height:1.2; white-space:pre; background-color:#1a1b26; color:#c0caf5;\">";

    for (int r = 0; r < m_rows && r < m_screen.size(); ++r) {
        if (r > 0) html += '\n';

        const auto &row = m_screen[r];

        // Find the last non-space character to avoid trailing spaces
        int lastNonSpace = -1;
        for (int c = row.size() - 1; c >= 0; --c) {
            if (row[c].ch != ' ' || !row[c].fgDefault || !row[c].bgDefault || row[c].reverse) {
                lastNonSpace = c;
                break;
            }
        }

        // Track current span attributes
        bool inSpan = false;
        uint32_t spanFg = 7;
        uint32_t spanBg = 0;
        bool spanBold = false;
        bool spanReverse = false;
        bool spanFgDefault = true;
        bool spanBgDefault = true;

        for (int c = 0; c <= lastNonSpace && c < row.size(); ++c) {
            const Cell &cell = row[c];

            bool needsSpan = !cell.fgDefault || !cell.bgDefault || cell.bold || cell.reverse;
            bool sameAttrs = (inSpan && cell.fg == spanFg && cell.bg == spanBg &&
                              cell.bold == spanBold && cell.reverse == spanReverse &&
                              cell.fgDefault == spanFgDefault &&
                              cell.bgDefault == spanBgDefault);

            if (inSpan && (!needsSpan || !sameAttrs)) {
                html += "</span>";
                inSpan = false;
            }

            if (needsSpan && !sameAttrs) {
                // Determine effective fg/bg (swap if reverse)
                QString fgColor, bgColor;
                if (cell.reverse) {
                    // Swap: fg becomes bg, bg becomes fg
                    bgColor = cell.fgDefault ? "#c0caf5" : colorToHtml(cell.fg, true, cell.bold);
                    fgColor = cell.bgDefault ? "#1a1b26" : colorToHtml(cell.bg, false, false);
                } else {
                    fgColor = cell.fgDefault ? "#c0caf5" : colorToHtml(cell.fg, true, cell.bold);
                    bgColor = cell.bgDefault ? "" : colorToHtml(cell.bg, false, false);
                }

                QString style = "color:" + fgColor;
                if (!bgColor.isEmpty()) {
                    style += ";background-color:" + bgColor;
                }
                if (cell.bold) {
                    style += ";font-weight:bold";
                }
                html += "<span style=\"" + style + "\">";
                inSpan = true;
                spanFg = cell.fg;
                spanBg = cell.bg;
                spanBold = cell.bold;
                spanReverse = cell.reverse;
                spanFgDefault = cell.fgDefault;
                spanBgDefault = cell.bgDefault;
            }

            QChar ch = cell.ch;
            if (ch == '<') html += "&lt;";
            else if (ch == '>') html += "&gt;";
            else if (ch == '&') html += "&amp;";
            else if (ch == '"') html += "&quot;";
            else html += ch;
        }

        if (inSpan) {
            html += "</span>";
        }
    }

    html += "</pre>";
    return html;
}

void VT100Emulator::switchToAltScreen() {
    if (m_useAltScreen) return;
    m_useAltScreen = true;

    // Save main screen
    m_altScreen = m_screen;
    m_altCursorRow = m_cursorRow;
    m_altCursorCol = m_cursorCol;

    // Clear screen for alt buffer
    for (auto &row : m_screen) {
        row.fill(Cell(), m_cols);
    }
    m_cursorRow = 0;
    m_cursorCol = 0;
}

void VT100Emulator::switchToMainScreen() {
    if (!m_useAltScreen) return;
    m_useAltScreen = false;

    // Restore main screen
    m_screen = m_altScreen;
    m_cursorRow = m_altCursorRow;
    m_cursorCol = m_altCursorCol;
}
