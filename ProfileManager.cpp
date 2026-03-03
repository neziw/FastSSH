#include "ProfileManager.h"

ProfileManager::ProfileManager(QObject *parent)
    : QObject(parent), m_settings("ZiumOS", "FastSSH") {
}

QVector<SSHProfile> ProfileManager::loadProfiles() {
    QVector<SSHProfile> profiles;
    int size = m_settings.beginReadArray("profiles");
    for (int i = 0; i < size; ++i) {
        m_settings.setArrayIndex(i);
        SSHProfile p;
        p.name = m_settings.value("name").toString();
        p.host = m_settings.value("host").toString();
        p.port = m_settings.value("port", 22).toInt();
        p.username = m_settings.value("username").toString();
        p.password = m_settings.value("password").toString();
        p.keyFilePath = m_settings.value("keyFilePath").toString();
        profiles.append(p);
    }
    m_settings.endArray();
    return profiles;
}

void ProfileManager::saveProfile(const SSHProfile &profile) {
    QVector<SSHProfile> profiles = loadProfiles();

    bool found = false;
    for (auto &p : profiles) {
        if (p.name == profile.name) {
            p = profile;
            found = true;
            break;
        }
    }
    if (!found) {
        profiles.append(profile);
    }

    m_settings.beginWriteArray("profiles", profiles.size());
    for (int i = 0; i < profiles.size(); ++i) {
        m_settings.setArrayIndex(i);
        m_settings.setValue("name", profiles[i].name);
        m_settings.setValue("host", profiles[i].host);
        m_settings.setValue("port", profiles[i].port);
        m_settings.setValue("username", profiles[i].username);
        m_settings.setValue("password", profiles[i].password);
        m_settings.setValue("keyFilePath", profiles[i].keyFilePath);
    }
    m_settings.endArray();
    m_settings.sync();
}

void ProfileManager::deleteProfile(const QString &name) {
    QVector<SSHProfile> profiles = loadProfiles();
    profiles.erase(
        std::remove_if(profiles.begin(), profiles.end(),
            [&name](const SSHProfile &p) { return p.name == name; }),
        profiles.end()
    );

    m_settings.beginWriteArray("profiles", profiles.size());
    for (int i = 0; i < profiles.size(); ++i) {
        m_settings.setArrayIndex(i);
        m_settings.setValue("name", profiles[i].name);
        m_settings.setValue("host", profiles[i].host);
        m_settings.setValue("port", profiles[i].port);
        m_settings.setValue("username", profiles[i].username);
        m_settings.setValue("password", profiles[i].password);
        m_settings.setValue("keyFilePath", profiles[i].keyFilePath);
    }
    m_settings.endArray();
    m_settings.sync();
}

SSHProfile ProfileManager::getProfile(const QString &name) {
    auto profiles = loadProfiles();
    for (const auto &p : profiles) {
        if (p.name == name) return p;
    }
    return {};
}
