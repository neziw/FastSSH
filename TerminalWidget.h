#ifndef TERMINALWIDGET_H
#define TERMINALWIDGET_H

#include <QWidget>
#include <QTextEdit>
#include <QKeyEvent>
#include <QVBoxLayout>

class SSHSession;
class VT100Emulator;

class TerminalWidget : public QWidget {
    Q_OBJECT

public:
    explicit TerminalWidget(QWidget *parent = nullptr);

    void setSession(SSHSession *session);
    void appendOutput(const QByteArray &data);
    void resetTerminal();

protected:
    bool event(QEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    SSHSession *m_session = nullptr;
    VT100Emulator *m_emulator = nullptr;
    QTextEdit *m_display = nullptr;

    int calculateCols() const;
    int calculateRows() const;
    void refreshDisplay();
};

#endif // TERMINALWIDGET_H
