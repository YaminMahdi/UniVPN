// Loaded only by the isolated CLI image. UniVPN handles authentication and routing.
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QFile>
#include <QGenericPlugin>
#include <QLabel>
#include <QLineEdit>
#include <QSaveFile>
#include <QTimer>

class UniVpnPlugin final : public QGenericPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QGenericPluginFactoryInterface_iid FILE "univpn.json")

    enum Phase { Initial, Challenge, Submitted, Online, Stopping, Failed };
    Phase phase = Initial;

    void report(Phase next, const char *state) {
        phase = next;
        QSaveFile out("/run/univpn/state");
        if (!out.open(QIODevice::WriteOnly) || out.write(state) < 0 || !out.commit())
            qFatal("Cannot report CLI state");
    }

    void login(QWidget *dialog) {
        auto *cert = dialog->findChild<QComboBox *>("USBKeyList");
        auto *pass = dialog->findChild<QLineEdit *>("le_cerPassword");
        auto *save = dialog->findChild<QAbstractButton *>("cb_savePass_2");
        auto *submit = dialog->findChild<QAbstractButton *>("pb_login_SSL");
        if (!cert || !cert->isVisible() || !pass || !pass->isVisible() ||
            !pass->isEnabled() || !submit || !submit->isVisible() || !save)
            return report(Failed, "unexpected-form");
        if (cert->count() != 1 || cert->currentText().trimmed().isEmpty())
            return report(Failed, "missing-certificate");

        // The CLI writes one line over a private pipe only after seeing "ready".
        report(Challenge, "ready");
        QFile fifo("/run/univpn/password");
        if (!fifo.open(QIODevice::ReadOnly))
            return report(Failed, "pipe-error");
        auto bytes = fifo.readLine(514);
        fifo.close();
        if (bytes.endsWith('\n')) bytes.chop(1);
        const auto password = QString::fromUtf8(bytes);
        bytes.fill(0);
        if (password.isEmpty() || password.size() > pass->maxLength() ||
            password.contains(QChar::Null) || password.contains(QChar::ReplacementCharacter))
            return report(Failed, "invalid-password-input");
        save->setChecked(false);
        // insert() emits textEdited, which UniVPN uses to switch from saved credentials.
        pass->selectAll();
        pass->insert(password);
        if (pass->text() != password || !submit->isEnabled())
            return report(Failed, "invalid-password-input");
        report(Submitted, "authenticating");
        submit->click();
    }

    void poll() {
        if (phase == Failed) return;
        if (phase == Submitted) {
            // Rejection can return straight to the form, with no modal dialog.
            // This log is private to one attempt and lives on tmpfs.
            QFile log("/home/vpnuser/UniVPN/log/UniVPN_UniVPNUI_0.log");
            if (log.open(QIODevice::ReadOnly)) {
                const auto result = log.readAll();
                if (result.contains("AUTH_MSGCODE_LOGIN_FAIL") ||
                    result.contains("AUTH_MSGCODE_LOGIN_USERPASSWD_ERROR"))
                    return report(Failed, "authentication-failed");
                if (result.contains("sslLogInRet=0 iRetValue=0") ||
                    result.contains("Main ui get login return][ret  is 0]"))
                    return report(Failed, "login-error");
            }
        }
        QWidget *main = nullptr, *dialog = nullptr;
        for (auto *widget : QApplication::topLevelWidgets()) {
            if (widget->inherits("MainUI")) main = widget;
            if (!widget->isVisible()) continue;
            if (widget->inherits("LoginKeyUI")) dialog = widget;
            else if (widget->isModal() && !widget->inherits("MainUI"))
                return report(Failed, phase == Submitted ? "login-error" : "client-dialog");
        }
        if (!main) return;
        auto *connect = main->findChild<QAbstractButton *>("pushButton_connect");
        auto *disconnect = main->findChild<QAbstractButton *>("pushButton_disconnect");
        if (phase == Initial && connect && connect->isVisible() && connect->isEnabled()) {
            auto *name = main->findChild<QLabel *>("label_netName");
            if (!name || name->text() != "VPN") return report(Failed, "profile-error");
            report(Challenge, "contacting");
            connect->click();
        } else if (phase == Challenge && dialog) {
            login(dialog);
        } else if (phase == Submitted && disconnect && disconnect->isVisibleTo(main) && disconnect->isEnabled()) {
            report(Online, "connected");
        } else if (phase == Online && QFile::exists("/run/univpn/stop") && disconnect) {
            report(Stopping, "disconnecting");
            disconnect->click();
        } else if ((phase == Stopping || phase == Online) && connect &&
                   connect->isVisibleTo(main) && connect->isEnabled()) {
            report(Failed, "disconnected");
            qApp->quit();
        }
    }

public:
    QObject *create(const QString &, const QString &) override {
        auto *timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, &UniVpnPlugin::poll);
        timer->start(250);
        return timer;
    }
};

#include "univpn.moc"
