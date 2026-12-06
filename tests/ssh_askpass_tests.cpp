// SSH Askpass test suite: the controller's prompt and its stdout contract
// (the passphrase plus a newline, then exit 0; cancel exits 1), the theme
// and translator against temp files, and the i18n catalogs and resources
// against the sources.

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include <unistd.h>

#include "askpasscontroller.h"
#include "theme.h"
#include "translator.h"

namespace {

QString writeFile(QTemporaryDir &dir, const QString &name, const QByteArray &content) {
    const QString path = dir.filePath(name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return {};
    file.write(content);
    return path;
}

QJsonObject loadCatalog(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

QStringList placeholders(const QString &text) {
    static const QRegularExpression re(QStringLiteral("%[0-9]+"));
    QStringList found;
    auto it = re.globalMatch(text);
    while (it.hasNext())
        found << it.next().captured(0);
    found.removeDuplicates();
    found.sort();
    return found;
}

// Runs `call` with stdout redirected to a file, and returns what was written.
template <typename F>
QByteArray captureStdout(F &&call) {
    QTemporaryDir dir;
    QFile out(dir.filePath(QStringLiteral("stdout")));
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return {};
    const int saved = ::dup(STDOUT_FILENO);
    if (saved < 0 || ::dup2(out.handle(), STDOUT_FILENO) < 0)
        return {};
    call();
    ::fsync(STDOUT_FILENO);
    ::dup2(saved, STDOUT_FILENO);
    ::close(saved);
    out.close();
    QFile reader(out.fileName());
    if (!reader.open(QIODevice::ReadOnly))
        return {};
    return reader.readAll();
}

} // namespace

class SshAskpassTests : public QObject {
    Q_OBJECT

private slots:
    void controllerPrompt();
    void controllerAcceptWritesPassphrase();
    void controllerCancel();
    void themeReadsColorsToml();
    void themeTextScaleFollowsShellToml();
    void translatorStatics();
    void translatorCatalog();
    void catalogParity();
    void resourcesCoverSources();
};

void SshAskpassTests::controllerPrompt() {
    AskpassController controller(QStringLiteral("Enter the passphrase for key /home/user/.ssh/id_ed25519"));
    QCOMPARE(controller.prompt(), QStringLiteral("Enter the passphrase for key /home/user/.ssh/id_ed25519"));
}

void SshAskpassTests::controllerAcceptWritesPassphrase() {
    AskpassController controller(QStringLiteral("Passphrase"));
    const QByteArray written = captureStdout([&] { controller.accept(QStringLiteral("s3cret pa55")); });
    // ssh reads one line from the askpass program's stdout.
    QCOMPARE(written, QByteArray("s3cret pa55\n"));
}

void SshAskpassTests::controllerCancel() {
    AskpassController controller(QStringLiteral("Passphrase"));
    // cancel() must not write anything and must not crash without a loop.
    const QByteArray written = captureStdout([&] { controller.cancel(); });
    QCOMPARE(written, QByteArray());
}

void SshAskpassTests::themeReadsColorsToml() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QDir().mkpath(dir.path() + QStringLiteral("/theme")));
    writeFile(dir, QStringLiteral("theme/colors.toml"),
              "mode = \"light\"\n"
              "accent = \"#FFD60A\"\n"
              "background = \"#FFFFFF\"\n"
              "foreground = \"#101010\"\n");

    Theme theme(dir.path());
    QCOMPARE(theme.accent(), QColor("#FFD60A"));
    QVERIFY(theme.light());

    QTemporaryDir dark;
    QVERIFY(dark.isValid());
    QVERIFY(QDir().mkpath(dark.path() + QStringLiteral("/theme")));
    writeFile(dark, QStringLiteral("theme/colors.toml"), "accent = \"#8AB4F8\"\n");
    Theme darkTheme(dark.path());
    QVERIFY(!darkTheme.light());
    QCOMPARE(darkTheme.accent(), QColor("#8AB4F8"));
}

void SshAskpassTests::themeTextScaleFollowsShellToml() {
    // `omarchy display text size` writes [font] base-size in shell.toml,
    // anchored at 12px = 1.0 and clamped to the layout range.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QCOMPARE(Theme::shellTextScale(dir.filePath(QStringLiteral("missing.toml"))), 0.0);

    const QString shell = writeFile(dir, QStringLiteral("shell.toml"),
                                    "[font]\nbase-size = 18 # comment\n");
    QVERIFY(!shell.isEmpty());
    QCOMPARE(Theme::shellTextScale(shell), 1.5);

    const QString clamped = writeFile(dir, QStringLiteral("big.toml"), "[font]\nbase-size = 99\n");
    QCOMPARE(Theme::shellTextScale(clamped), 2.0);
    const QString outside = writeFile(dir, QStringLiteral("other.toml"), "[other]\nbase-size = 18\n");
    QCOMPARE(Theme::shellTextScale(outside), 0.0);

    QCOMPARE(Theme::textScaleFor(11), 1.0);
    QCOMPARE(Theme::textScaleFor(0), 1.0);

    // A theme with a shell.toml next to it exposes the live scale.
    QVERIFY(QDir().mkpath(dir.path() + QStringLiteral("/theme")));
    writeFile(dir, QStringLiteral("theme/shell.toml"), "[font]\nbase-size = 24\n");
    writeFile(dir, QStringLiteral("theme/colors.toml"), "accent = \"#FFD60A\"\n");
    Theme theme(dir.path());
    theme.followSystemFont();
    QVERIFY(theme.textScale() >= 1.9); // 24px clamped toward 2.0
    QVERIFY(!theme.fontFamily().isEmpty());
}

void SshAskpassTests::translatorStatics() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString lang = writeFile(dir, QStringLiteral("language"), "da\n");
    QCOMPARE(Translator::readLanguage(lang), QStringLiteral("da"));
    QCOMPARE(Translator::readLanguage(dir.filePath(QStringLiteral("missing"))), QStringLiteral("en"));
    QCOMPARE(Translator::readLanguage(writeFile(dir, QStringLiteral("bad"), "not a code!\n")), QStringLiteral("en"));

    QCOMPARE(Translator::pluralCategory(QStringLiteral("en"), 1), QStringLiteral("one"));
    QCOMPARE(Translator::pluralCategory(QStringLiteral("en"), 2), QStringLiteral("other"));
    QCOMPARE(Translator::pluralCategory(QStringLiteral("ar"), 0), QStringLiteral("zero"));
    QCOMPARE(Translator::pluralCategory(QStringLiteral("ar"), 2), QStringLiteral("two"));
}

void SshAskpassTests::translatorCatalog() {
    const QString i18n = QStringLiteral(SSH_ASKPASS_SOURCE_DIR) + QStringLiteral("/src/i18n");
    const QJsonObject danish = loadCatalog(i18n + QStringLiteral("/da.json"));
    QVERIFY(!danish.isEmpty());
    const QString source = QStringLiteral("Unlock");
    QVERIFY(danish.contains(source));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString langFile = writeFile(dir, QStringLiteral("language"), "da\n");
    Translator translator(langFile, i18n);
    QCOMPARE(translator.language(), QStringLiteral("da"));
    QCOMPARE(translator.translate("Main", source.toUtf8().constData()), danish.value(source).toString());

    const QString enFile = writeFile(dir, QStringLiteral("en-language"), "en\n");
    Translator english(enFile, i18n);
    QCOMPARE(english.translate("Main", source.toUtf8().constData()), source);
}

void SshAskpassTests::catalogParity() {
    const QString i18n = QStringLiteral(SSH_ASKPASS_SOURCE_DIR) + QStringLiteral("/src/i18n");
    const QJsonObject english = loadCatalog(i18n + QStringLiteral("/en.json"));
    QVERIFY(!english.isEmpty());

    const QDir dir(i18n);
    const QStringList catalogs = dir.entryList({QStringLiteral("*.json")}, QDir::Files);
    QVERIFY(catalogs.size() >= 2);
    for (const QString &name : catalogs) {
        if (name == QStringLiteral("en.json"))
            continue;
        const QJsonObject catalog = loadCatalog(dir.filePath(name));
        QVERIFY2(!catalog.isEmpty(), qPrintable(name + " is not valid JSON"));
        QCOMPARE(catalog.keys(), english.keys());
        for (auto it = english.constBegin(); it != english.constEnd(); ++it) {
            const QJsonValue translated = catalog.value(it.key());
            if (it.value().isObject()) {
                QVERIFY2(translated.isObject(), qPrintable(name + ": " + it.key()));
                QVERIFY2(translated.toObject().contains(QStringLiteral("other")),
                         qPrintable(name + ": " + it.key() + " lacks an other form"));
            } else {
                QVERIFY2(translated.isString(), qPrintable(name + ": " + it.key()));
                QCOMPARE(placeholders(translated.toString()), placeholders(it.value().toString()));
            }
        }
    }
}

void SshAskpassTests::resourcesCoverSources() {
    const QString root = QStringLiteral(SSH_ASKPASS_SOURCE_DIR);
    QFile qrc(root + QStringLiteral("/src/resources.qrc"));
    QVERIFY(qrc.open(QIODevice::ReadOnly));
    const QString listed = QString::fromUtf8(qrc.readAll());

    const QDir src(root + QStringLiteral("/src"));
    QStringList missing;
    for (const QString &name : src.entryList({QStringLiteral("*.qml")}, QDir::Files))
        if (!listed.contains(name))
            missing << name;
    const QDir i18n(root + QStringLiteral("/src/i18n"));
    for (const QString &name : i18n.entryList({QStringLiteral("*.json")}, QDir::Files))
        if (!listed.contains(name))
            missing << QStringLiteral("i18n/") + name;
    QVERIFY2(missing.isEmpty(), qPrintable("not in resources.qrc: " + missing.join(QStringLiteral(", "))));
}

QTEST_MAIN(SshAskpassTests)
#include "ssh_askpass_tests.moc"
