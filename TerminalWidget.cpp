#include "TerminalWidget.h"
#include "SSHSession.h"
#include "VT100Emulator.h"

#include <QFont>
#include <QFontMetrics>
#include <QScrollBar>

TerminalWidget::TerminalWidget(QWidget *parent) : QWidget(parent) {
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // Display widget (read-only QTextEdit for HTML rendering)
    m_display = new QTextEdit(this);
    m_display->setReadOnly(true);
    m_display->setUndoRedoEnabled(false);

    // Terminal font
    QFont monoFont("JetBrains Mono", 11);
    if (!monoFont.exactMatch()) {
        monoFont = QFont("Monospace", 11);
    }
    monoFont.setStyleHint(QFont::Monospace);
    m_display->setFont(monoFont);

    // Dark terminal theme
    m_display->setStyleSheet(
        "QTextEdit {"
        "  background-color: #1a1b26;"
        "  color: #c0caf5;"
        "  border: none;"
        "  padding: 0px;"
        "  selection-background-color: #33467c;"
        "  selection-color: #c0caf5;"
        "}"
    );

    m_display->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    m_display->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_display->setLineWrapMode(QTextEdit::NoWrap);
    m_display->setFocusPolicy(Qt::NoFocus);

    // Set document default stylesheet to ensure dark background renders properly
    m_display->document()->setDefaultStyleSheet(
        "body { background-color: #1a1b26; color: #c0caf5; }"
        "pre { background-color: #1a1b26; color: #c0caf5; margin: 0; padding: 8px; }"
    );

    layout->addWidget(m_display);

    m_emulator = new VT100Emulator(120, 40);

    setFocusPolicy(Qt::StrongFocus);
    setStyleSheet("background-color: #1a1b26;");

    m_display->installEventFilter(this);
}

void TerminalWidget::setSession(SSHSession *session) {
    m_session = session;
}

void TerminalWidget::appendOutput(const QByteArray &data) {
    m_emulator->processData(data);

    // Check if emulator has pending response (e.g., cursor position report)
    QByteArray response = m_emulator->pendingResponse();
    if (!response.isEmpty() && m_session) {
        m_session->sendData(response);
        m_emulator->clearResponse();
    }

    refreshDisplay();
}

void TerminalWidget::refreshDisplay() {
    QString html = m_emulator->toHtml();

    // Save scroll position  
    auto *scrollBar = m_display->verticalScrollBar();
    bool wasAtBottom = scrollBar->value() >= scrollBar->maximum() - 10;

    m_display->setHtml(html);

    // Auto-scroll to bottom if was at bottom
    if (wasAtBottom) {
        scrollBar->setValue(scrollBar->maximum());
    }
}

bool TerminalWidget::event(QEvent *e) {
    // Intercept Tab/Backtab/arrow keys BEFORE Qt's focus navigation handles them
    if (e->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent*>(e);
        int key = ke->key();
        if (key == Qt::Key_Tab || key == Qt::Key_Backtab ||
            key == Qt::Key_Up || key == Qt::Key_Down ||
            key == Qt::Key_Left || key == Qt::Key_Right) {
            keyPressEvent(ke);
            return true;
        }
    }
    return QWidget::event(e);
}

bool TerminalWidget::eventFilter(QObject *obj, QEvent *e) {
    if (obj == m_display) {
        // Forward key events from QTextEdit to our handler
        if (e->type() == QEvent::KeyPress) {
            auto *ke = static_cast<QKeyEvent*>(e);
            keyPressEvent(ke);
            return true;
        }
        // Forward mouse press to grab focus on our widget
        if (e->type() == QEvent::MouseButtonPress) {
            setFocus();
        }
    }
    return QWidget::eventFilter(obj, e);
}

void TerminalWidget::keyPressEvent(QKeyEvent *event) {
    if (!m_session) {
        QWidget::keyPressEvent(event);
        return;
    }

    QByteArray data;

    // Handle special keys
    if (event->modifiers() & Qt::ControlModifier) {
        int key = event->key();
        if (key >= Qt::Key_A && key <= Qt::Key_Z) {
            // Ctrl+A = 0x01, Ctrl+C = 0x03, etc.
            char ctrl = static_cast<char>(key - Qt::Key_A + 1);
            data.append(ctrl);
        }
    } else {
        switch (event->key()) {
            case Qt::Key_Return:
            case Qt::Key_Enter:
                data.append('\r');
                break;
            case Qt::Key_Backspace:
                data.append('\x7f');
                break;
            case Qt::Key_Tab:
                data.append('\t');
                break;
            case Qt::Key_Escape:
                data.append('\x1b');
                break;
            case Qt::Key_Up:
                data.append("\x1b[A");
                break;
            case Qt::Key_Down:
                data.append("\x1b[B");
                break;
            case Qt::Key_Right:
                data.append("\x1b[C");
                break;
            case Qt::Key_Left:
                data.append("\x1b[D");
                break;
            case Qt::Key_Home:
                data.append("\x1b[H");
                break;
            case Qt::Key_End:
                data.append("\x1b[F");
                break;
            case Qt::Key_Delete:
                data.append("\x1b[3~");
                break;
            case Qt::Key_PageUp:
                data.append("\x1b[5~");
                break;
            case Qt::Key_PageDown:
                data.append("\x1b[6~");
                break;
            case Qt::Key_Insert:
                data.append("\x1b[2~");
                break;
            case Qt::Key_F1:  data.append("\x1bOP"); break;
            case Qt::Key_F2:  data.append("\x1bOQ"); break;
            case Qt::Key_F3:  data.append("\x1bOR"); break;
            case Qt::Key_F4:  data.append("\x1bOS"); break;
            case Qt::Key_F5:  data.append("\x1b[15~"); break;
            case Qt::Key_F6:  data.append("\x1b[17~"); break;
            case Qt::Key_F7:  data.append("\x1b[18~"); break;
            case Qt::Key_F8:  data.append("\x1b[19~"); break;
            case Qt::Key_F9:  data.append("\x1b[20~"); break;
            case Qt::Key_F10: data.append("\x1b[21~"); break;
            case Qt::Key_F11: data.append("\x1b[23~"); break;
            case Qt::Key_F12: data.append("\x1b[24~"); break;
            default: {
                QString text = event->text();
                if (!text.isEmpty()) {
                    data.append(text.toUtf8());
                }
                break;
            }
        }
    }

    if (!data.isEmpty()) {
        m_session->sendData(data);
    }

    // Don't call base — we handle all input ourselves
}

void TerminalWidget::resetTerminal() {
    m_emulator->clear();
    refreshDisplay();
}

void TerminalWidget::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);

    int cols = calculateCols();
    int rows = calculateRows();

    if (cols > 0 && rows > 0) {
        m_emulator->resize(cols, rows);

        if (m_session && m_session->isConnected()) {
            m_session->resizePty(cols, rows);
        }
    }
}

int TerminalWidget::calculateCols() const {
    QFontMetrics fm(m_display->font());
    int charWidth = fm.horizontalAdvance('M');
    if (charWidth <= 0) charWidth = 8;
    return (m_display->viewport()->width() - 16) / charWidth;
}

int TerminalWidget::calculateRows() const {
    QFontMetrics fm(m_display->font());
    int charHeight = fm.height();
    if (charHeight <= 0) charHeight = 16;
    return (m_display->viewport()->height() - 16) / charHeight;
}
