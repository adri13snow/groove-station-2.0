#include <QCoreApplication>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QTimer>
#include <QtQml>

#if defined(Q_OS_ANDROID)
#include <QJniObject>
#endif

#include "audio/audiooutput.h"
#include "control/controlobject.h"
#include "control/qmlcontrolproxy.h"
#include "engine/fxstation/fxstation.h"

namespace {

#if defined(Q_OS_ANDROID)
/// The screen stays on while the app is in front: a sequencer that you play
/// live shouldn't go to sleep in the middle of a set
/// Full screen: no status bar, no navigation bar (they come back with a swipe
/// from the edge and hide again by themselves)
void goImmersive() {
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([] {
        QJniObject activity = QNativeInterface::QAndroidApplication::context();
        if (!activity.isValid()) {
            return;
        }
        QJniObject window = activity.callObjectMethod("getWindow", "()Landroid/view/Window;");
        if (!window.isValid()) {
            return;
        }
        QJniObject decor = window.callObjectMethod("getDecorView", "()Landroid/view/View;");
        if (decor.isValid()) {
            // LAYOUT_STABLE | LAYOUT_HIDE_NAVIGATION | LAYOUT_FULLSCREEN |
            // HIDE_NAVIGATION | FULLSCREEN | IMMERSIVE_STICKY
            constexpr jint kImmersive = 0x100 | 0x200 | 0x400 | 0x2 | 0x4 | 0x1000;
            decor.callMethod<void>("setSystemUiVisibility", "(I)V", kImmersive);
        }
    });
}

void keepScreenOn() {
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([] {
        QJniObject activity = QNativeInterface::QAndroidApplication::context();
        if (!activity.isValid()) {
            return;
        }
        QJniObject window = activity.callObjectMethod("getWindow", "()Landroid/view/Window;");
        if (window.isValid()) {
            constexpr jint kFlagKeepScreenOn = 0x00000080;
            window.callMethod<void>("addFlags", "(I)V", kFlagKeepScreenOn);
        }
    });
}
#endif

} // namespace

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("GrooveStation"));
    QCoreApplication::setApplicationName(QStringLiteral("GrooveStation"));

    // `import Mixxx 1.0 as Mixxx` in the QML files, as in Mixxx
    qmlRegisterType<QmlControlProxy>("Mixxx", 1, 0, "ControlProxy");

    // The engine makes all the controls ([FxStation] and [GrooveStation]) as
    // it is created, which is before the interface asks for them
    mixxx::FxStation station;
    AudioOutput audio(&station);

    // Changes that the audio thread makes reach the interface from here
    QTimer flushTimer;
    flushTimer.setInterval(16);
    QObject::connect(&flushTimer, &QTimer::timeout, &ControlObject::flushPending);
    flushTimer.start();

    QQmlApplicationEngine engine;
    QObject::connect(
            &engine,
            &QQmlApplicationEngine::objectCreationFailed,
            &app,
            [] { QCoreApplication::exit(1); },
            Qt::QueuedConnection);
    engine.loadFromModule("GrooveApp", "Main");

    audio.start();
    // No sound while the app is in the background: nothing keeps it alive
    // there, and the output belongs to whoever is in front
    QObject::connect(&app, &QGuiApplication::applicationStateChanged, &audio, [&audio](Qt::ApplicationState state) {
        if (state == Qt::ApplicationSuspended) {
            audio.stop();
        } else if (state == Qt::ApplicationActive) {
            audio.start();
#if defined(Q_OS_ANDROID)
            goImmersive();
#endif
        }
    });

#if defined(Q_OS_ANDROID)
    keepScreenOn();
    goImmersive();
#endif

    return app.exec();
}
