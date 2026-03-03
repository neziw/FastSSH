#ifndef PROFILEMANAGER_H
#define PROFILEMANAGER_H

#include <QObject>
#include <QSettings>
#include <QString>
#include <QVector>

struct SSHProfile {
    QString name;
    QString host;
    int port = 22;
    QString username;
    QString password;
    QString keyFilePath;
};

class ProfileManager : public QObject {
    Q_OBJECT

public:
    explicit ProfileManager(QObject *parent = nullptr);

    QVector<SSHProfile> loadProfiles();
    void saveProfile(const SSHProfile &profile);
    void deleteProfile(const QString &name);
    SSHProfile getProfile(const QString &name);

private:
    QSettings m_settings;
};

#endif // PROFILEMANAGER_H
