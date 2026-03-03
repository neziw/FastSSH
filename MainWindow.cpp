#include "MainWindow.h"

#include <QApplication>
#include <QFileDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QStatusBar>
#include <QStyle>
#include <QFormLayout>
#include <QSplitter>

// ─── MainWindow ─────────────────────────────────────────────────────────────────

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setWindowTitle(tr("FastSSH"));
    resize(1100, 700);
    setMinimumSize(800, 500);

    m_profileManager = new ProfileManager(this);
    m_sshSession = new SSHSession(this);

    // SSH signals
    connect(m_sshSession, &SSHSession::connected, this, &MainWindow::onSSHConnected);
    connect(m_sshSession, &SSHSession::disconnected, this, &MainWindow::onSSHDisconnected);
    connect(m_sshSession, &SSHSession::errorOccurred, this, &MainWindow::onSSHError);
    connect(m_sshSession, &SSHSession::dataReceived, this, &MainWindow::onSSHData);

    auto *central = new QWidget;
    auto *mainLayout = new QHBoxLayout(central);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // ─── Sidebar ────────────────────────────────────────────────────────────────

    auto *sidebar = new QWidget;
    sidebar->setFixedWidth(320);
    sidebar->setStyleSheet("background-color: palette(window); border-right: 1px solid palette(mid);");
    auto *sidebarLayout = new QVBoxLayout(sidebar);
    sidebarLayout->setContentsMargins(12, 12, 12, 12);
    sidebarLayout->setSpacing(10);

    // Title
    auto *titleLbl = new QLabel(tr("FastSSH"));
    QFont titleFont = titleLbl->font();
    titleFont.setPointSize(18);
    titleFont.setBold(true);
    titleLbl->setFont(titleFont);
    sidebarLayout->addWidget(titleLbl);

    auto *subtitleLbl = new QLabel(tr("SSH Connection Manager"));
    subtitleLbl->setStyleSheet("color: gray; margin-bottom: 5px;");
    sidebarLayout->addWidget(subtitleLbl);

    // Search
    m_searchBox = new QLineEdit;
    m_searchBox->setPlaceholderText(tr("Search profiles..."));
    m_searchBox->setClearButtonEnabled(true);
    m_searchBox->addAction(QApplication::style()->standardIcon(QStyle::SP_FileDialogContentsView), QLineEdit::LeadingPosition);
    connect(m_searchBox, &QLineEdit::textChanged, this, &MainWindow::onSearchChanged);
    sidebarLayout->addWidget(m_searchBox);

    // Profile List
    auto *profileLabel = new QLabel(tr("Saved Profiles"));
    QFont plf = profileLabel->font();
    plf.setBold(true);
    profileLabel->setFont(plf);
    sidebarLayout->addWidget(profileLabel);

    m_profileList = new QListWidget;
    m_profileList->setFrameShape(QFrame::NoFrame);
    m_profileList->setStyleSheet(
        "QListWidget { background: transparent; }"
        "QListWidget::item { padding: 8px; border-radius: 6px; }"
        "QListWidget::item:selected { background: palette(highlight); color: palette(highlightedText); }"
    );
    m_profileList->setIconSize(QSize(32, 32));
    connect(m_profileList, &QListWidget::currentRowChanged, this, &MainWindow::onProfileSelected);
    sidebarLayout->addWidget(m_profileList, 1);

    // ─── Connection Form ────────────────────────────────────────────────────────

    auto *formGroup = new QGroupBox(tr("Connection"));
    auto *formLayout = new QFormLayout(formGroup);
    formLayout->setContentsMargins(10, 15, 10, 10);
    formLayout->setSpacing(6);

    m_hostEdit = new QLineEdit;
    m_hostEdit->setPlaceholderText(tr("hostname or IP"));
    formLayout->addRow(tr("Host:"), m_hostEdit);

    m_portSpin = new QSpinBox;
    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(22);
    formLayout->addRow(tr("Port:"), m_portSpin);

    m_userEdit = new QLineEdit;
    m_userEdit->setPlaceholderText(tr("username"));
    formLayout->addRow(tr("User:"), m_userEdit);

    m_passEdit = new QLineEdit;
    m_passEdit->setPlaceholderText(tr("password"));
    m_passEdit->setEchoMode(QLineEdit::Password);
    formLayout->addRow(tr("Password:"), m_passEdit);

    auto *keyRow = new QHBoxLayout;
    m_keyEdit = new QLineEdit;
    m_keyEdit->setPlaceholderText(tr("(optional) path to private key"));
    m_keyBrowseBtn = new QPushButton(tr("..."));
    m_keyBrowseBtn->setFixedWidth(32);
    connect(m_keyBrowseBtn, &QPushButton::clicked, this, &MainWindow::onBrowseKey);
    keyRow->addWidget(m_keyEdit);
    keyRow->addWidget(m_keyBrowseBtn);
    formLayout->addRow(tr("Key:"), keyRow);

    sidebarLayout->addWidget(formGroup);

    // Buttons
    auto *btnLayout = new QHBoxLayout;
    btnLayout->setSpacing(6);

    m_connectBtn = new QPushButton(tr("Connect"));
    m_connectBtn->setStyleSheet(
        "QPushButton { background-color: #22c55e; color: white; border: none; padding: 8px 16px; border-radius: 6px; font-weight: bold; }"
        "QPushButton:hover { background-color: #16a34a; }"
        "QPushButton:disabled { background-color: #555; color: #999; }"
    );
    connect(m_connectBtn, &QPushButton::clicked, this, &MainWindow::onConnect);
    btnLayout->addWidget(m_connectBtn);

    m_disconnectBtn = new QPushButton(tr("Disconnect"));
    m_disconnectBtn->setEnabled(false);
    m_disconnectBtn->setStyleSheet(
        "QPushButton { background-color: #ef4444; color: white; border: none; padding: 8px 16px; border-radius: 6px; font-weight: bold; }"
        "QPushButton:hover { background-color: #dc2626; }"
        "QPushButton:disabled { background-color: #555; color: #999; }"
    );
    connect(m_disconnectBtn, &QPushButton::clicked, this, &MainWindow::onDisconnect);
    btnLayout->addWidget(m_disconnectBtn);

    sidebarLayout->addLayout(btnLayout);

    auto *btnLayout2 = new QHBoxLayout;
    btnLayout2->setSpacing(6);

    m_saveBtn = new QPushButton(tr("Save Profile"));
    m_saveBtn->setStyleSheet(
        "QPushButton { background-color: palette(button); padding: 6px 12px; border-radius: 6px; border: 1px solid palette(mid); }"
        "QPushButton:hover { background-color: palette(light); }"
    );
    connect(m_saveBtn, &QPushButton::clicked, this, &MainWindow::onSaveProfile);
    btnLayout2->addWidget(m_saveBtn);

    m_deleteBtn = new QPushButton(tr("Delete"));
    m_deleteBtn->setStyleSheet(
        "QPushButton { padding: 6px 12px; border-radius: 6px; border: 1px solid palette(mid); color: #ef4444; }"
        "QPushButton:hover { background-color: rgba(239,68,68,0.1); }"
    );
    connect(m_deleteBtn, &QPushButton::clicked, this, &MainWindow::onDeleteProfile);
    btnLayout2->addWidget(m_deleteBtn);

    sidebarLayout->addLayout(btnLayout2);

    mainLayout->addWidget(sidebar);

    // ─── Right Panel ────────────────────────────────────────────────────────────

    m_stack = new QStackedWidget;

    // Welcome page
    m_welcomePage = buildWelcomePage();
    m_stack->addWidget(m_welcomePage);

    // Terminal
    m_terminal = new TerminalWidget;
    m_terminal->setSession(m_sshSession);
    m_stack->addWidget(m_terminal);

    m_stack->setCurrentWidget(m_welcomePage);
    mainLayout->addWidget(m_stack, 1);

    setCentralWidget(central);

    // Status bar
    m_statusLabel = new QLabel(tr("Disconnected"));
    statusBar()->addPermanentWidget(m_statusLabel);
    statusBar()->setStyleSheet("QStatusBar { border-top: 1px solid palette(mid); }");

    // Load profiles
    populateProfileList();
}

// ─── Welcome Page ───────────────────────────────────────────────────────────────

QWidget *MainWindow::buildWelcomePage() {
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setAlignment(Qt::AlignCenter);

    auto *icon = new QLabel;
    icon->setPixmap(QApplication::style()->standardIcon(QStyle::SP_ComputerIcon).pixmap(96, 96));
    icon->setAlignment(Qt::AlignCenter);
    layout->addWidget(icon);

    auto *title = new QLabel(tr("FastSSH"));
    QFont tf = title->font();
    tf.setPointSize(28);
    tf.setBold(true);
    title->setFont(tf);
    title->setAlignment(Qt::AlignCenter);
    layout->addWidget(title);

    auto *desc = new QLabel(tr("Fill in the connection details and click Connect,\nor select a saved profile from the sidebar."));
    desc->setStyleSheet("color: gray; margin-top: 10px;");
    desc->setAlignment(Qt::AlignCenter);
    layout->addWidget(desc);

    auto *shortcutsLbl = new QLabel(
        tr("<br><b>Keyboard shortcuts:</b><br>"
           "Ctrl+C — interrupt<br>"
           "Ctrl+D — logout<br>"
           "Ctrl+L — clear screen<br>"
           "Tab — autocomplete")
    );
    shortcutsLbl->setStyleSheet("color: gray; margin-top: 20px;");
    shortcutsLbl->setAlignment(Qt::AlignCenter);
    layout->addWidget(shortcutsLbl);

    page->setStyleSheet("background-color: palette(base);");
    return page;
}

// ─── Profile List ───────────────────────────────────────────────────────────────

void MainWindow::populateProfileList(const QString &filter) {
    m_profileList->clear();
    auto profiles = m_profileManager->loadProfiles();

    for (const auto &p : profiles) {
        if (!filter.isEmpty() && !p.name.contains(filter, Qt::CaseInsensitive) &&
            !p.host.contains(filter, Qt::CaseInsensitive))
            continue;

        auto *item = new QListWidgetItem(m_profileList);
        item->setText(p.name);
        item->setToolTip(QString("%1@%2:%3").arg(p.username, p.host, QString::number(p.port)));
        item->setData(Qt::UserRole, p.name);
        item->setIcon(QApplication::style()->standardIcon(QStyle::SP_DriveNetIcon));
    }
}

void MainWindow::onProfileSelected(int row) {
    if (row < 0 || row >= m_profileList->count()) return;

    QString name = m_profileList->item(row)->data(Qt::UserRole).toString();
    SSHProfile profile = m_profileManager->getProfile(name);
    fillFormFromProfile(profile);
}

void MainWindow::onSearchChanged(const QString &text) {
    populateProfileList(text);
}

void MainWindow::fillFormFromProfile(const SSHProfile &profile) {
    m_hostEdit->setText(profile.host);
    m_portSpin->setValue(profile.port);
    m_userEdit->setText(profile.username);
    m_passEdit->setText(profile.password);
    m_keyEdit->setText(profile.keyFilePath);
}

SSHProfile MainWindow::profileFromForm() const {
    SSHProfile p;
    p.host = m_hostEdit->text().trimmed();
    p.port = m_portSpin->value();
    p.username = m_userEdit->text().trimmed();
    p.password = m_passEdit->text();
    p.keyFilePath = m_keyEdit->text().trimmed();

    // Generate name from user@host
    if (p.name.isEmpty()) {
        p.name = QString("%1@%2").arg(p.username, p.host);
    }
    return p;
}

// ─── Actions ────────────────────────────────────────────────────────────────────

void MainWindow::onConnect() {
    SSHProfile profile = profileFromForm();

    if (profile.host.isEmpty()) {
        QMessageBox::warning(this, tr("Error"), tr("Please enter a hostname."));
        return;
    }
    if (profile.username.isEmpty()) {
        QMessageBox::warning(this, tr("Error"), tr("Please enter a username."));
        return;
    }

    m_connectBtn->setEnabled(false);
    m_connectBtn->setText(tr("Connecting..."));
    m_statusLabel->setText(tr("Connecting to %1...").arg(profile.host));
    QApplication::processEvents();

    m_terminal->resetTerminal();

    bool ok = m_sshSession->connectToHost(profile.host, profile.port,
                                           profile.username, profile.password,
                                           profile.keyFilePath);
    if (!ok) {
        m_connectBtn->setEnabled(true);
        m_connectBtn->setText(tr("Connect"));
    }
}

void MainWindow::onDisconnect() {
    m_sshSession->disconnect();
}

void MainWindow::onSaveProfile() {
    SSHProfile profile = profileFromForm();

    if (profile.host.isEmpty()) {
        QMessageBox::warning(this, tr("Error"), tr("Please enter a hostname."));
        return;
    }

    // Let user choose a name
    if (m_profileList->currentItem()) {
        profile.name = m_profileList->currentItem()->data(Qt::UserRole).toString();
    }
    if (profile.name.isEmpty()) {
        profile.name = QString("%1@%2").arg(profile.username, profile.host);
    }

    m_profileManager->saveProfile(profile);
    populateProfileList();
    m_statusLabel->setText(tr("Profile '%1' saved").arg(profile.name));
}

void MainWindow::onDeleteProfile() {
    if (!m_profileList->currentItem()) {
        QMessageBox::information(this, tr("Info"), tr("Select a profile to delete."));
        return;
    }

    QString name = m_profileList->currentItem()->data(Qt::UserRole).toString();

    auto reply = QMessageBox::question(this, tr("Delete Profile"),
        tr("Delete profile '%1'?").arg(name),
        QMessageBox::Yes | QMessageBox::No);

    if (reply == QMessageBox::Yes) {
        m_profileManager->deleteProfile(name);
        populateProfileList();
        m_statusLabel->setText(tr("Profile deleted"));
    }
}

void MainWindow::onBrowseKey() {
    QString file = QFileDialog::getOpenFileName(this, tr("Select SSH Key"),
        QDir::homePath() + "/.ssh",
        tr("All Files (*);;PEM Files (*.pem);;Key Files (*.key *.pub)"));
    if (!file.isEmpty()) {
        m_keyEdit->setText(file);
    }
}

// ─── SSH Callbacks ──────────────────────────────────────────────────────────────

void MainWindow::onSSHConnected() {
    setConnectionState(true);
    m_stack->setCurrentWidget(m_terminal);
    m_terminal->setFocus();
    m_statusLabel->setText(tr("Connected to %1").arg(m_hostEdit->text()));
}

void MainWindow::onSSHDisconnected() {
    setConnectionState(false);
    m_statusLabel->setText(tr("Disconnected"));
}

void MainWindow::onSSHError(const QString &error) {
    setConnectionState(false);
    QMessageBox::critical(this, tr("SSH Error"), error);
    m_statusLabel->setText(tr("Error: %1").arg(error));
}

void MainWindow::onSSHData(const QByteArray &data) {
    m_terminal->appendOutput(data);
}

void MainWindow::setConnectionState(bool connected) {
    m_connectBtn->setEnabled(!connected);
    m_connectBtn->setText(tr("Connect"));
    m_disconnectBtn->setEnabled(connected);
    m_hostEdit->setEnabled(!connected);
    m_portSpin->setEnabled(!connected);
    m_userEdit->setEnabled(!connected);
    m_passEdit->setEnabled(!connected);
    m_keyEdit->setEnabled(!connected);
    m_keyBrowseBtn->setEnabled(!connected);

    if (!connected) {
        m_stack->setCurrentWidget(m_welcomePage);
    }
}
