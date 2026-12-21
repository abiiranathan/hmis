#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QMessageBox>
#include <QStandardPaths>
#include "appstyle.hpp"
#include "mainwindow.hpp"

static QString SqlitePath(const QString& dbName) {
    const QString homeDir = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    QString dbPath = homeDir + QDir::separator() + dbName;
    return dbPath;
}

static PostgresOptions loadPostgresOptions() {
    const QByteArray dbName = qgetenv("PGDATABASE");
    QByteArray host = qgetenv("PGHOST");
    const QByteArray user = qgetenv("PGUSER");
    const QByteArray password = qgetenv("PGPASSWORD");
    const QByteArray port = qgetenv("PGPORT");

    if (host.isEmpty()) {
        host = "127.0.0.1";
    }

    int portInt = 5432;
    if (port.isEmpty()) {
        bool ok;
        const int newPort = port.toInt(&ok);
        if (ok) {
            portInt = newPort;
        }
    }

    if (dbName.isEmpty()) {
        throw std::runtime_error("PGDATABASE environment variable is not set");
    }

    if (user.isEmpty()) {
        throw std::runtime_error("PGUSER environment variable is not set");
    }

    if (password.isEmpty()) {
        throw std::runtime_error("PGPASSWORD environment variable is not set");
    }

    return {dbName, user, password, host, portInt};
}

static MysqlOptions loadMysqlOptions() {
    const QByteArray dbName = qgetenv("MYSQL_DATABASE");
    QByteArray host = qgetenv("MYSQL_HOST");
    const QByteArray user = qgetenv("MYSQL_USER");
    const QByteArray password = qgetenv("MYSQL_PASSWORD");
    const QByteArray port = qgetenv("MYSQL_PORT");

    if (host.isEmpty()) {
        host = "127.0.0.1";
    }

    int portInt = 3306;
    if (!port.isEmpty()) {
        bool ok;
        const int newPort = port.toInt(&ok);
        if (ok) {
            portInt = newPort;
        }
    }

    if (dbName.isEmpty()) {
        throw std::runtime_error("MYSQL_DATABASE environment variable is not set");
    }

    if (user.isEmpty()) {
        throw std::runtime_error("MYSQL_USER environment variable is not set");
    }

    if (password.isEmpty()) {
        throw std::runtime_error("MYSQL_PASSWORD environment variable is not set");
    }

    return {dbName, user, password, host, portInt};
}

static ConnOptions loadConnOptions() {
    const QByteArray driver = qgetenv("HMIS_DB_DRIVER");
    if (driver.isEmpty() || driver == "sqlite3") {
        return ConnOptions(SqliteOptions(SqlitePath("hmis.sqlite3")));
    }
    if (driver == "postgresql") {
        return ConnOptions(loadPostgresOptions());
    }
    if (driver == "mysql") {
        return ConnOptions(loadMysqlOptions());
    }
    throw std::runtime_error("Unknown driver");
}

static void setPallete(QApplication& app) {
    QPalette palette;
    palette.setColor(QPalette::Window, QColor(238, 243, 247));
    palette.setColor(QPalette::WindowText, QColor(30, 41, 59));
    palette.setColor(QPalette::Base, Qt::white);
    palette.setColor(QPalette::AlternateBase, QColor(248, 250, 252));
    palette.setColor(QPalette::ToolTipBase, QColor(15, 23, 42));
    palette.setColor(QPalette::ToolTipText, QColor(248, 250, 252));
    palette.setColor(QPalette::Text, QColor(30, 41, 59));
    palette.setColor(QPalette::Button, Qt::white);
    palette.setColor(QPalette::ButtonText, QColor(30, 41, 59));
    palette.setColor(QPalette::Link, QColor(15, 118, 110));
    palette.setColor(QPalette::Highlight, QColor(15, 118, 110));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::PlaceholderText, QColor(148, 163, 184));
    app.setPalette(palette);
}

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("HMIS");
    app.setApplicationVersion("2.6.0");
    app.setOrganizationName("Yo Medical Files (U) Limited");
    app.setOrganizationDomain("yomedicalfiles.com");
    app.setApplicationDisplayName("HMIS");
    app.setQuitOnLastWindowClosed(true);
    QCoreApplication::setAttribute(Qt::AA_DisableSessionManager);

    // Initialize resources
    Q_INIT_RESOURCE(Resources);

    // Set application style and compact default font.
    // Linux keeps the system font; Windows picks the best available modern UI font.
    app.setStyle("Fusion");
    QFont appFont = app.font();
    appFont.setPointSize(9);
#ifdef Q_OS_WIN
    const QStringList preferredFonts = {"Segoe UI Variable Text", "Segoe UI Variable", "Segoe UI",
                                        "Calibri", "Arial"};
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QStringList availableFamilies = QFontDatabase::families();
#else
    const QStringList availableFamilies = QFontDatabase().families();
#endif
    for (const QString& family : preferredFonts) {
        if (availableFamilies.contains(family, Qt::CaseInsensitive)) {
            appFont.setFamily(family);
            break;
        }
    }
#endif
    app.setFont(appFont);

    // Set application palette and stylesheet
    setPallete(app);
    app.setStyleSheet(applicationStyleSheet());

    Database db;

    try {
        // Supported drivers: sqlite3, postgresql, mysql
        db.Connect(loadConnOptions());
        db.createSchema();
        if (!db.cleanupDuplicateDiagnoses()) {
            qWarning() << "Unable to clean duplicate diagnoses";
        }
    } catch (const std::runtime_error& e) {
        QMessageBox::critical(nullptr, "Database Connection", e.what());
        return EXIT_FAILURE;
    }

    MainWindow window(db);
    window.showMaximized();
    return app.exec();
}
