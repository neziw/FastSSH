#include "SSHSession.h"
#include <QCoreApplication>

SSHSession::SSHSession(QObject *parent) : QObject(parent) {
}

SSHSession::~SSHSession() {
    cleanup();
}

bool SSHSession::connectToHost(const QString &host, int port, const QString &username,
                                const QString &password, const QString &keyFilePath) {
    cleanup();

    m_session = ssh_new();
    if (!m_session) {
        emit errorOccurred(tr("Failed to create SSH session"));
        return false;
    }

    // Configure session
    ssh_options_set(m_session, SSH_OPTIONS_HOST, host.toUtf8().constData());
    ssh_options_set(m_session, SSH_OPTIONS_PORT, &port);
    ssh_options_set(m_session, SSH_OPTIONS_USER, username.toUtf8().constData());

    // Set timeout
    int timeout = 10;
    ssh_options_set(m_session, SSH_OPTIONS_TIMEOUT, &timeout);

    // Connect
    int rc = ssh_connect(m_session);
    if (rc != SSH_OK) {
        QString err = QString::fromUtf8(ssh_get_error(m_session));
        emit errorOccurred(tr("Connection failed: %1").arg(err));
        cleanup();
        return false;
    }

    // Authenticate
    bool authOk = false;

    // 1. Try key-based auth first
    if (!keyFilePath.isEmpty()) {
        authOk = authenticateKey(keyFilePath);
    }

    // 2. Try password auth if password is provided
    if (!authOk && !password.isEmpty()) {
        authOk = authenticatePassword(password);
    }

    // 3. Try keyboard-interactive auth
    if (!authOk) {
        int rc = ssh_userauth_kbdint(m_session, nullptr, nullptr);
        if (rc == SSH_AUTH_SUCCESS) {
            authOk = true;
        } else if (rc == SSH_AUTH_INFO && !password.isEmpty()) {
            // Answer prompts with the provided password
            int nprompts = ssh_userauth_kbdint_getnprompts(m_session);
            for (int p = 0; p < nprompts; ++p) {
                ssh_userauth_kbdint_setanswer(m_session, p, password.toUtf8().constData());
            }
            rc = ssh_userauth_kbdint(m_session, nullptr, nullptr);
            if (rc == SSH_AUTH_SUCCESS) {
                authOk = true;
            }
        }
    }

    // 4. Try none auth (some servers allow it)
    if (!authOk) {
        int rc = ssh_userauth_none(m_session, nullptr);
        if (rc == SSH_AUTH_SUCCESS) {
            authOk = true;
        }
    }

    if (!authOk) {
        emit errorOccurred(tr("Authentication failed"));
        cleanup();
        return false;
    }

    // Open shell channel
    if (!openShellChannel()) {
        cleanup();
        return false;
    }

    // Set up non-blocking read via socket notifier
    socket_t fd = ssh_get_fd(m_session);
    if (fd >= 0) {
        m_notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
        connect(m_notifier, &QSocketNotifier::activated, this, &SSHSession::onReadyRead);
    }

    m_connected = true;
    emit connected();
    return true;
}

bool SSHSession::authenticatePassword(const QString &password) {
    int rc = ssh_userauth_password(m_session, nullptr, password.toUtf8().constData());
    return rc == SSH_AUTH_SUCCESS;
}

bool SSHSession::authenticateKey(const QString &keyFilePath) {
    ssh_key key = nullptr;
    int rc = ssh_pki_import_privkey_file(keyFilePath.toUtf8().constData(),
                                          nullptr, nullptr, nullptr, &key);
    if (rc != SSH_OK) {
        // Try with empty passphrase
        return false;
    }

    rc = ssh_userauth_publickey(m_session, nullptr, key);
    ssh_key_free(key);
    return rc == SSH_AUTH_SUCCESS;
}

bool SSHSession::openShellChannel() {
    m_channel = ssh_channel_new(m_session);
    if (!m_channel) {
        emit errorOccurred(tr("Failed to create channel"));
        return false;
    }

    int rc = ssh_channel_open_session(m_channel);
    if (rc != SSH_OK) {
        emit errorOccurred(tr("Failed to open channel: %1").arg(ssh_get_error(m_session)));
        ssh_channel_free(m_channel);
        m_channel = nullptr;
        return false;
    }

    // Request PTY
    rc = ssh_channel_request_pty_size(m_channel, "xterm-256color", 120, 40);
    if (rc != SSH_OK) {
        emit errorOccurred(tr("Failed to request PTY: %1").arg(ssh_get_error(m_session)));
        ssh_channel_close(m_channel);
        ssh_channel_free(m_channel);
        m_channel = nullptr;
        return false;
    }

    // Request shell
    rc = ssh_channel_request_shell(m_channel);
    if (rc != SSH_OK) {
        emit errorOccurred(tr("Failed to start shell: %1").arg(ssh_get_error(m_session)));
        ssh_channel_close(m_channel);
        ssh_channel_free(m_channel);
        m_channel = nullptr;
        return false;
    }

    return true;
}

void SSHSession::sendData(const QByteArray &data) {
    if (!m_connected || !m_channel) return;

    int written = ssh_channel_write(m_channel, data.constData(), data.size());
    if (written < 0) {
        emit errorOccurred(tr("Write error"));
        disconnect();
    }
}

void SSHSession::resizePty(int cols, int rows) {
    if (!m_connected || !m_channel) return;
    ssh_channel_change_pty_size(m_channel, cols, rows);
}

void SSHSession::onReadyRead() {
    if (!m_channel) return;

    char buffer[16384];
    int nbytes;

    // Read stdout
    while ((nbytes = ssh_channel_read_nonblocking(m_channel, buffer, sizeof(buffer), 0)) > 0) {
        emit dataReceived(QByteArray(buffer, nbytes));
    }

    // Read stderr
    while ((nbytes = ssh_channel_read_nonblocking(m_channel, buffer, sizeof(buffer), 1)) > 0) {
        emit dataReceived(QByteArray(buffer, nbytes));
    }

    // Check if channel closed
    if (ssh_channel_is_eof(m_channel) || ssh_channel_is_closed(m_channel)) {
        disconnect();
    }
}

void SSHSession::disconnect() {
    if (!m_connected) return;
    cleanup();
    emit disconnected();
}

bool SSHSession::isConnected() const {
    return m_connected;
}

void SSHSession::cleanup() {
    m_connected = false;

    if (m_notifier) {
        m_notifier->setEnabled(false);
        delete m_notifier;
        m_notifier = nullptr;
    }

    if (m_channel) {
        ssh_channel_send_eof(m_channel);
        ssh_channel_close(m_channel);
        ssh_channel_free(m_channel);
        m_channel = nullptr;
    }

    if (m_session) {
        ssh_disconnect(m_session);
        ssh_free(m_session);
        m_session = nullptr;
    }
}
