#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "ProfileManager.h"
#include "SSHSession.h"
#include "TerminalWidget.h"

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    void onConnect();
    void onDisconnect();
    void onSaveProfile();
    void onDeleteProfile();
    void onProfileSelected(int row);
    void onSearchChanged(const QString &text);
    void onBrowseKey();

    void onSSHConnected();
    void onSSHDisconnected();
    void onSSHError(const QString &error);
    void onSSHData(const QByteArray &data);

private:
    ProfileManager *m_profileManager;
    SSHSession *m_sshSession;

    // Sidebar
    QLineEdit *m_searchBox;
    QListWidget *m_profileList;

    // Connection form
    QLineEdit *m_hostEdit;
    QSpinBox *m_portSpin;
    QLineEdit *m_userEdit;
    QLineEdit *m_passEdit;
    QLineEdit *m_keyEdit;
    QPushButton *m_keyBrowseBtn;
    QPushButton *m_connectBtn;
    QPushButton *m_disconnectBtn;
    QPushButton *m_saveBtn;
    QPushButton *m_deleteBtn;

    // Right panel
    QStackedWidget *m_stack;
    QWidget *m_welcomePage;
    TerminalWidget *m_terminal;

    // Status bar
    QLabel *m_statusLabel;

    void populateProfileList(const QString &filter = {});
    void fillFormFromProfile(const SSHProfile &profile);
    SSHProfile profileFromForm() const;
    void setConnectionState(bool connected);
    QWidget *buildWelcomePage();
};

#endif // MAINWINDOW_H
