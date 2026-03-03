#ifndef SSHSESSION_H
#define SSHSESSION_H

#include <QObject>
#include <QSocketNotifier>
#include <libssh/libssh.h>

class SSHSession : public QObject {
    Q_OBJECT

public:
    explicit SSHSession(QObject *parent = nullptr);
    ~SSHSession() override;

    bool connectToHost(const QString &host, int port, const QString &username,
                       const QString &password, const QString &keyFilePath);
    void disconnect();
    bool isConnected() const;
    void sendData(const QByteArray &data);
    void resizePty(int cols, int rows);

signals:
    void connected();
    void disconnected();
    void dataReceived(const QByteArray &data);
    void errorOccurred(const QString &error);

private slots:
    void onReadyRead();

private:
    ssh_session m_session = nullptr;
    ssh_channel m_channel = nullptr;
    QSocketNotifier *m_notifier = nullptr;
    bool m_connected = false;

    bool authenticatePassword(const QString &password);
    bool authenticateKey(const QString &keyFilePath);
    bool openShellChannel();
    void cleanup();
};

#endif // SSHSESSION_H
