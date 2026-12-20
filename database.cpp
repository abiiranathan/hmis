#include "database.hpp"
#include <qmessagebox.h>

#include <QDate>
#include <QDir>
#include <QFileDialog>
#include <QHash>
#include <QMessageBox>
#include <QSet>
#include <QStringList>
#include <algorithm>
#include <exception>
#include <utility>

static QString normalizeDiagnosisName(const QString& name) {
    // Compare case-insensitively and ignore leading/trailing or repeated whitespace.
    return name.simplified().toCaseFolded();
}

static QString canonicalDiagnosisName(const QString& name) {
    QString simplified = name.simplified();
    const QString key = simplified.toCaseFolded();
    static const QHash<QString, QString> aliases = {
        {QStringLiteral("arthritis"), QStringLiteral("Arthritis")},
        {QStringLiteral("athritis"), QStringLiteral("Arthritis")},
        {QStringLiteral("blighted ovum"), QStringLiteral("Blighted ovum")},
        {QStringLiteral("oblighted ovum"), QStringLiteral("Blighted ovum")},
        {QStringLiteral("cellulitis"), QStringLiteral("Cellulitis")},
        {QStringLiteral("cough or cold"), QStringLiteral("Cough or cold - No pneumonia")},
        {QStringLiteral("cough or cold - no pneumonia"),
         QStringLiteral("Cough or cold - No pneumonia")},
        {QStringLiteral("cough or cold - no pneumonias"),
         QStringLiteral("Cough or cold - No pneumonia")},
        {QStringLiteral("cough or cold no-pneumonia"),
         QStringLiteral("Cough or cold - No pneumonia")},
        {QStringLiteral("no pneumonia"), QStringLiteral("Cough or cold - No pneumonia")},
        {QStringLiteral("family planning"), QStringLiteral("Family Planning")},
        {QStringLiteral("family planing"), QStringLiteral("Family Planning")},
        {QStringLiteral("gerd"), QStringLiteral("GERD")},
        {QStringLiteral("gurd"), QStringLiteral("GERD")},
        {QStringLiteral("hemiplegia"), QStringLiteral("Hemiplegia")},
        {QStringLiteral("nemiplagia"), QStringLiteral("Hemiplegia")},
        {QStringLiteral("hookworm infestation"), QStringLiteral("Hookworm infestation")},
        {QStringLiteral("hypocalcemia"), QStringLiteral("Hypocalcemia")},
        {QStringLiteral("hypocalcaemia"), QStringLiteral("Hypocalcemia")},
        {QStringLiteral("immunisation"), QStringLiteral("Immunization")},
        {QStringLiteral("immunization"), QStringLiteral("Immunization")},
        {QStringLiteral("malaria in pregnancy"), QStringLiteral("Malaria in Pregnancy")},
        {QStringLiteral("menorrhagia"), QStringLiteral("Menorrhagia")},
        {QStringLiteral("mennorrhagia"), QStringLiteral("Menorrhagia")},
        {QStringLiteral("obstetric scan"), QStringLiteral("Obstetric Scan")},
        {QStringLiteral("septicaemia"), QStringLiteral("Septicaemia")},
        {QStringLiteral("severe acute malnutrition(sam)"),
         QStringLiteral("Severe Acute Malnutrition(SAM)")},
        {QStringLiteral("suspected malaria"), QStringLiteral("Suspected Malaria")},
        {QStringLiteral("syphilis"), QStringLiteral("Syphilis")},
        {QStringLiteral("syhpillis"), QStringLiteral("Syphilis")},
        {QStringLiteral("tinea carporis"), QStringLiteral("Tinea corporis")},
        {QStringLiteral("tinea carpitis"), QStringLiteral("Tinea corporis")},
        {QStringLiteral("tinea corporis"), QStringLiteral("Tinea corporis")},
    };
    const auto it = aliases.constFind(key);
    if (it != aliases.constEnd()) {
        return it.value();
    }
    return simplified;
}

Database::Database() = default;

void Database::Connect(const ConnOptions& options) {
    if (!options.isValid()) {
        throw std::runtime_error("Invalid connection options");
    }

    const QString driverName = options.getDriverName();
    if (!QSqlDatabase::isDriverAvailable(driverName)) {
        throw std::runtime_error("Unsupported driver: " + driverName.toStdString());
    }

    db = QSqlDatabase::addDatabase(driverName);

    switch (options.getDriver()) {
        case Driver::SQLITE: {
            const auto& opt = options.get<SqliteOptions>();
            db.setDatabaseName(opt.dbName);
            break;
        }
        case Driver::POSTGRES: {
            const auto& opt = options.get<PostgresOptions>();
            db.setHostName(opt.getHost());
            db.setPort(opt.getPort());
            db.setDatabaseName(opt.getDbName());
            db.setUserName(opt.getUser());
            db.setPassword(opt.getPassword());
            break;
        }
        case Driver::MYSQL: {
            const auto& opt = options.get<MysqlOptions>();
            db.setHostName(opt.getHost());
            db.setPort(opt.getPort());
            db.setDatabaseName(opt.getDbName());
            db.setUserName(opt.getUser());
            db.setPassword(opt.getPassword());
            break;
        }
    }

    if (!db.open()) {
        throw std::runtime_error("Database connection failed: " +
                                 db.lastError().text().toStdString());
    }

    m_connOptions = options;
}

void Database::createSchema() {
    // Based on the driver, create the schema with the appropriate primary key syntax
    const Driver driver = m_connOptions.getDriver();
    QString primaryKeyDef;

    if (driver == Driver::SQLITE) {
        primaryKeyDef = "id integer NOT NULL PRIMARY KEY AUTOINCREMENT";
    } else if (driver == Driver::POSTGRES) {
        primaryKeyDef = "id SERIAL PRIMARY KEY";
    } else if (driver == Driver::MYSQL) {
        primaryKeyDef = "id INT NOT NULL AUTO_INCREMENT PRIMARY KEY";
    } else {
        throw std::runtime_error("Unsupported database driver");
    }

    const QString queryString =
        "CREATE TABLE IF NOT EXISTS hmis (" + primaryKeyDef + ", " + "age_category TEXT NOT NULL," +
        "month int NOT NULL, " + "year int NOT NULL, " +
        "sex TEXT CHECK(sex IN ('Male', 'Female')) NOT NULL, " +
        "new_attendance TEXT CHECK(new_attendance IN ('YES', 'NO')) NOT NULL " +
        "DEFAULT 'YES', diagnosis TEXT DEFAULT '', ip_number varchar(100) NOT "
        "NULL, UNIQUE(ip_number,year,month))";

    QSqlQuery query;
    if (!query.exec(queryString)) {
        throw std::runtime_error("Error creating table: " + query.lastError().text().toStdString());
    }

    // Create a table for diagnoses
    const QString diagnosisQuery = "CREATE TABLE IF NOT EXISTS diagnoses(" + primaryKeyDef + "," +
                                   "name TEXT NOT NULL UNIQUE)";

    if (!query.exec(diagnosisQuery)) {
        throw std::runtime_error("Error creating table: " + query.lastError().text().toStdString());
    }

    const QString referralQuery =
        "CREATE TABLE IF NOT EXISTS referrals(" + primaryKeyDef + ", " +
        "age_category TEXT NOT NULL, " + "sex TEXT CHECK(sex IN ('Male', 'Female')) NOT NULL, " +
        "referred_to TEXT NOT NULL, month int NOT NULL, year int NOT NULL)";

    if (!query.exec(referralQuery)) {
        throw std::runtime_error("Error creating referrals table: " +
                                 query.lastError().text().toStdString());
    }

    const auto antenatalTableSql = [&primaryKeyDef] {
        return "CREATE TABLE IF NOT EXISTS antenatal_visits (" + primaryKeyDef + ", " +
               "serial_no TEXT NOT NULL, client_no TEXT NOT NULL, date_recorded TEXT NOT NULL, "
               "anc_visit TEXT NOT NULL, referral_status TEXT NOT NULL, ipt_dose TEXT, iron TEXT, "
               "folic_acid TEXT, free_llin TEXT, syphilis TEXT NOT NULL, pmtct_code TEXT NOT NULL, "
               "art TEXT)";
    };

    if (!query.exec(antenatalTableSql())) {
        throw std::runtime_error("Error creating antenatal_visits table: " +
                                 query.lastError().text().toStdString());
    }

    // Migrate the older, more detailed ANC table if it exists.
    QSqlQuery columnCheck;
    if (!columnCheck.exec("SELECT referral_status FROM antenatal_visits WHERE 1=0")) {
        if (!query.exec("ALTER TABLE antenatal_visits RENAME TO antenatal_visits_legacy")) {
            throw std::runtime_error("Error migrating antenatal_visits table: " +
                                     query.lastError().text().toStdString());
        }
        if (!query.exec(antenatalTableSql())) {
            throw std::runtime_error("Error re-creating antenatal_visits table: " +
                                     query.lastError().text().toStdString());
        }
        const QString migrateQuery =
            "INSERT INTO antenatal_visits (serial_no, client_no, date_recorded, anc_visit, "
            "referral_status, ipt_dose, iron, folic_acid, free_llin, syphilis, pmtct_code, art) "
            "SELECT serial_no, client_no, date_recorded, anc_visit, referal_status, ipt_dose, "
            "iron, folic_acid, free_llin, syphilis, pmtct_code, art "
            "FROM antenatal_visits_legacy";
        if (!query.exec(migrateQuery)) {
            throw std::runtime_error("Error copying antenatal_visits data: " +
                                     query.lastError().text().toStdString());
        }
        if (!query.exec("DROP TABLE antenatal_visits_legacy")) {
            throw std::runtime_error("Error removing legacy antenatal_visits table: " +
                                     query.lastError().text().toStdString());
        }
    }
}

bool Database::cleanupDuplicateDiagnoses() {
    if (!db.transaction()) {
        qWarning() << "CleanupDiagnoses: Failed to start transaction:" << db.lastError();
        return false;
    }

    const auto rollback = [&] {
        db.rollback();
        return false;
    };

    QList<QPair<int, QString>> diagnosisRows;
    QSqlQuery query;
    if (!query.exec("SELECT id, name FROM diagnoses ORDER BY id")) {
        qWarning() << "CleanupDiagnoses: Failed to read diagnoses:" << query.lastError();
        return rollback();
    }
    while (query.next()) {
        diagnosisRows.append({query.value(0).toInt(), query.value(1).toString()});
    }

    QHash<QString, int> keeperByCanonical;
    QList<int> deleteIds;
    QList<QPair<int, QString>> renameIds;
    for (const auto& row : diagnosisRows) {
        const QString canonical = canonicalDiagnosisName(row.second);
        if (!keeperByCanonical.contains(canonical)) {
            keeperByCanonical.insert(canonical, row.first);
            if (row.second != canonical) {
                renameIds.append({row.first, canonical});
            }
        } else {
            deleteIds.append(row.first);
        }
    }

    QSqlQuery updateQuery;
    if (!updateQuery.prepare("DELETE FROM diagnoses WHERE id = :id")) {
        qWarning() << "CleanupDiagnoses: Failed to prepare delete:" << updateQuery.lastError();
        return rollback();
    }
    for (const int id : deleteIds) {
        updateQuery.bindValue(":id", id);
        if (!updateQuery.exec()) {
            qWarning() << "CleanupDiagnoses: Failed to delete diagnosis:"
                       << updateQuery.lastError();
            return rollback();
        }
    }

    if (!updateQuery.prepare("UPDATE diagnoses SET name = :name WHERE id = :id")) {
        qWarning() << "CleanupDiagnoses: Failed to prepare update:" << updateQuery.lastError();
        return rollback();
    }
    for (const auto& rename : renameIds) {
        updateQuery.bindValue(":name", rename.second);
        updateQuery.bindValue(":id", rename.first);
        if (!updateQuery.exec()) {
            qWarning() << "CleanupDiagnoses: Failed to update diagnosis:"
                       << updateQuery.lastError();
            return rollback();
        }
    }

    QList<QPair<int, QString>> hmisRows;
    if (!query.exec("SELECT id, diagnosis FROM hmis")) {
        qWarning() << "CleanupDiagnoses: Failed to read HMIS rows:" << query.lastError();
        return rollback();
    }
    while (query.next()) {
        hmisRows.append({query.value(0).toInt(), query.value(1).toString()});
    }

    QSqlQuery hmisUpdate;
    if (!hmisUpdate.prepare("UPDATE hmis SET diagnosis = :diagnosis WHERE id = :id")) {
        qWarning() << "CleanupDiagnoses: Failed to prepare HMIS update:" << hmisUpdate.lastError();
        return rollback();
    }
    for (const auto& row : hmisRows) {
        QStringList updatedDiagnoses;
        QSet<QString> seen;
        const QStringList parts = row.second.split("____");
        for (const QString& part : parts) {
            const QString canonical = canonicalDiagnosisName(part);
            if (canonical.isEmpty()) {
                continue;
            }
            const QString key = normalizeDiagnosisName(canonical);
            if (seen.contains(key)) {
                continue;
            }
            seen.insert(key);
            updatedDiagnoses << canonical;
        }
        const QString updatedField = updatedDiagnoses.join("____");
        if (updatedField == row.second) {
            continue;
        }
        hmisUpdate.bindValue(":diagnosis", updatedField);
        hmisUpdate.bindValue(":id", row.first);
        if (!hmisUpdate.exec()) {
            qWarning() << "CleanupDiagnoses: Failed to update HMIS row:" << hmisUpdate.lastError();
            return rollback();
        }
    }

    if (!db.commit()) {
        qWarning() << "CleanupDiagnoses: Failed to commit:" << db.lastError();
        return rollback();
    }
    return true;
}

QString Database::getLastError() { return db.lastError().text(); }

HMISData Database::fetchHMISData(int year, int month) {
    QSqlQuery query;

    query.prepare("SELECT * FROM hmis WHERE year=:year AND month=:month");
    query.bindValue(":year", year);
    query.bindValue(":month", month);

    HMISData rows{};

    if (query.exec()) {
        while (query.next()) {
            HMISRow row;
            row.id = query.value(0).toInt();
            row.ageCategory = query.value(1).toString();
            row.month = query.value(2).toInt();
            row.year = query.value(3).toInt();
            row.sex = query.value(4).toString();
            row.newAttendance = query.value(5).toString();
            row.diagnoses = query.value(6).toString().split(dxSeparator);
            row.ipNumber = query.value(7).toString();
            rows << row;
        }
    }
    return rows;
}

bool Database::saveNewRow(const NewHMISData& data) {
    QSqlQuery checkQuery;
    checkQuery.prepare(
        "SELECT COUNT(*) FROM hmis WHERE ip_number = :ip_number "
        "AND month = :month AND year = :year;");

    checkQuery.bindValue(":ip_number", data.ipNumber);
    checkQuery.bindValue(":month", data.month);
    checkQuery.bindValue(":year", data.year);

    if (!checkQuery.exec()) {
        QMessageBox::warning(
            nullptr, "DB ERROR",
            "Error checking for duplicate IP number:" + checkQuery.lastError().text());
        return false;
    }

    if (checkQuery.next() && checkQuery.value(0).toInt() > 0) {
        QMessageBox::warning(nullptr, "Duplicate IP Number",
                             "IP number already exists for the given month and year.");
        return false;
    }

    QSqlQuery query;
    query.prepare(
        "INSERT INTO hmis (age_category, month, year, sex, new_attendance, "
        "diagnosis, ip_number) "
        "VALUES(:age_category, :month, :year, :sex, :new_attendance, "
        ":diagnosis, :ip_number);");

    query.bindValue(":age_category", data.ageCategory);
    query.bindValue(":month", data.month);
    query.bindValue(":year", data.year);
    query.bindValue(":sex", data.sex);
    query.bindValue(":new_attendance", data.newAttendance);
    query.bindValue(":diagnosis", data.diagnoses.join(dxSeparator));
    query.bindValue(":ip_number", data.ipNumber);

    if (!query.exec()) {
        qWarning() << "Database error while inserting new row:" << query.lastError().text();
        return false;
    }

    return true;
}

// Latest Ip Number
QString Database::nextIPNumber(int year, int month) {
    QSqlQuery query;
    QString ipNumber;

    query.prepare(
        "SELECT ip_number FROM hmis WHERE year=:year AND month=:month "
        "ORDER BY id DESC LIMIT 1");
    query.bindValue(":year", year);
    query.bindValue(":month", month);

    if (query.exec() && query.next()) {
        ipNumber = query.value(0).toString();
        if (!ipNumber.isEmpty()) {
            bool ok;
            int ipNumberInt = ipNumber.toInt(&ok);
            if (ok) {
                ipNumberInt++;  // Increment
                // Format with leading zeros
                ipNumber = QString("%1").arg(ipNumberInt, 3, 10, QChar('0'));
            }
        }
    }

    return ipNumber;
}

bool Database::updateHMISRow(const HMISRow& data) {
    QSqlQuery query;
    query.prepare(
        "UPDATE hmis SET ip_number=:ip_number, new_attendance=:new_attendance, "
        "sex=:sex,"
        "age_category=:age_category, diagnosis=:diagnosis WHERE id=:id");

    query.bindValue(":ip_number", data.ipNumber);
    query.bindValue(":new_attendance", data.newAttendance);
    query.bindValue(":sex", data.sex);
    query.bindValue(":age_category", data.ageCategory);
    query.bindValue(":diagnosis", data.diagnoses.join(dxSeparator));
    query.bindValue(":id", data.id);

    if (!query.exec()) {
        qWarning() << "Database error while updating row:" << query.lastError().text();
        return false;
    }
    return true;
}

// Returns all diagnoses registered in the system.
std::optional<QList<Diagnosis>> Database::getAllDiagnoses() {
    QList<Diagnosis> list;
    QSqlQuery query;
    if (!query.exec("SELECT id, name FROM diagnoses")) {
        qWarning() << "Failed to execute getAllDiagnoses query:" << query.lastError();
        return std::nullopt;
    }

    list.reserve(query.size());

    while (query.next()) {
        list << Diagnosis{.id = query.value("id").toInt(), .name = query.value("name").toString()};
    }

    return list;
}

bool Database::insertDiagnoses(const QStringList& diagnoses) {
    if (diagnoses.isEmpty()) {
        return true;
    }

    QSet<QString> normalizedInputs;
    for (const QString& diagnosis : diagnoses) {
        const QString normalized = normalizeDiagnosisName(diagnosis);
        if (normalized.isEmpty() || normalizedInputs.contains(normalized) ||
            diagnosisExists(diagnosis)) {
            return false;
        }
        normalizedInputs.insert(normalized);
    }

    QSqlQuery query;
    // Start transaction with RAII-like scope
    struct TransactionGuard {
        QSqlDatabase& db;
        bool active;
        explicit TransactionGuard(QSqlDatabase& d) : db(d), active(db.transaction()) {}
        ~TransactionGuard() {
            if (active) {
                db.rollback();
            }
        }

        bool commit() {
            if (active) {
                active = false;
                return db.commit();
            }
            return true;
        }
    } guard(db);

    if (!guard.active) {
        qWarning() << "InsertDiagnoses: Failed to start transaction:" << db.lastError();
        return false;
    }

    if (!query.prepare("INSERT INTO diagnoses(name) VALUES(:name)")) {
        qWarning() << "Failed to prepare insert diagnoses query:" << query.lastError();
        return false;
    }

    // For each diagnosis in the list, bind the value and execute
    for (const QString& diagnosis : diagnoses) {
        query.bindValue(":name", diagnosis);

        if (!query.exec()) {
            qWarning() << "Insert diagnosis failed:" << query.lastError();
            return false;
        }
    }

    if (!guard.commit()) {
        qWarning() << "InsertDiagnoses: Failed to commit transaction:" << db.lastError();
        return false;  // Treat commit failure as a full failure
    }

    return true;
}

// Check if a diagnosis with the given name exists, ignoring case and whitespace differences.
bool Database::diagnosisExists(const QString& name) {
    const QString target = normalizeDiagnosisName(name);
    if (target.isEmpty()) {
        return false;
    }

    QSqlQuery query;
    if (!query.exec("SELECT name FROM diagnoses")) {
        qWarning() << "Failed to execute diagnosis exists query:" << query.lastError();
        return false;
    }

    while (query.next()) {
        if (normalizeDiagnosisName(query.value(0).toString()) == target) {
            return true;
        }
    }
    return false;
}

bool Database::saveNewReferral(const NewReferralData& data) {
    QSqlQuery query;
    query.prepare(
        "INSERT INTO referrals (age_category, sex, referred_to, month, year) "
        "VALUES(:age_category, :sex, :referred_to, :month, :year)");
    query.bindValue(":age_category", data.ageCategory);
    query.bindValue(":sex", data.sex);
    query.bindValue(":referred_to", data.referredTo);
    query.bindValue(":month", data.month);
    query.bindValue(":year", data.year);

    if (!query.exec()) {
        qWarning() << "Database error while inserting referral:" << query.lastError().text();
        return false;
    }
    return true;
}

ReferralData Database::fetchReferrals(int year, int month) {
    QSqlQuery query;
    query.prepare(
        "SELECT id, age_category, sex, referred_to, month, year FROM referrals "
        "WHERE year=:year AND month=:month ORDER BY referred_to, id");
    query.bindValue(":year", year);
    query.bindValue(":month", month);

    ReferralData referrals;
    if (query.exec()) {
        while (query.next()) {
            ReferralRow row;
            row.id = query.value(0).toInt();
            row.ageCategory = query.value(1).toString();
            row.sex = query.value(2).toString();
            row.referredTo = query.value(3).toString();
            row.month = query.value(4).toInt();
            row.year = query.value(5).toInt();
            referrals << row;
        }
    }
    return referrals;
}

int Database::latestRecordedMonth(int year, int maxMonth) {
    const auto latestInTable = [&](const QString& table) {
        QSqlQuery query;
        query.prepare(
            QString("SELECT MAX(month) FROM %1 WHERE year=:year AND month<=:maxMonth").arg(table));
        query.bindValue(":year", year);
        query.bindValue(":maxMonth", maxMonth);
        if (query.exec() && query.next()) {
            return query.value(0).toInt();
        }
        return 0;
    };

    const int maxHmis = latestInTable("hmis");
    const int maxReferrals = latestInTable("referrals");
    return std::max(maxHmis, maxReferrals);
}

bool Database::saveAntenatalVisit(const AntenatalVisit& visit) {
    QSqlQuery query;
    query.prepare(
        "INSERT INTO antenatal_visits (serial_no, client_no, date_recorded, anc_visit, "
        "referral_status, ipt_dose, iron, folic_acid, free_llin, syphilis, pmtct_code, art) "
        "VALUES (:serial_no, :client_no, :date_recorded, :anc_visit, :referral_status, :ipt_dose, "
        ":iron, :folic_acid, :free_llin, :syphilis, :pmtct_code, :art)");

    query.bindValue(":serial_no", visit.serialNo);
    query.bindValue(":client_no", visit.clientNo);
    query.bindValue(":date_recorded", visit.dateRecorded);
    query.bindValue(":anc_visit", visit.ancVisit);
    query.bindValue(":referral_status", visit.referralStatus);
    query.bindValue(":ipt_dose", visit.iptDose);
    query.bindValue(":iron", visit.iron);
    query.bindValue(":folic_acid", visit.folicAcid);
    query.bindValue(":free_llin", visit.freeLlin);
    query.bindValue(":syphilis", visit.syphilis);
    query.bindValue(":pmtct_code", visit.pmtctCode);
    query.bindValue(":art", visit.art);

    if (!query.exec()) {
        qWarning() << "Database error while inserting antenatal visit:" << query.lastError().text();
        return false;
    }
    return true;
}

AntenatalData Database::fetchAntenatalVisits(int year, int month) {
    QSqlQuery query;
    query.prepare(
        "SELECT id, serial_no, client_no, date_recorded, anc_visit, referral_status, ipt_dose, "
        "iron, folic_acid, free_llin, syphilis, pmtct_code, art "
        "FROM antenatal_visits WHERE date_recorded >= :start AND date_recorded < :end "
        "ORDER BY date_recorded, id");
    const QDate start(year, month, 1);
    query.bindValue(":start", start.toString(Qt::ISODate));
    query.bindValue(":end", start.addMonths(1).toString(Qt::ISODate));

    AntenatalData visits;
    if (!query.exec()) {
        qWarning() << "Failed to fetch antenatal visits:" << query.lastError().text();
        return visits;
    }

    while (query.next()) {
        AntenatalVisit visit;
        int column = 0;
        visit.id = query.value(column++).toInt();
        visit.serialNo = query.value(column++).toString();
        visit.clientNo = query.value(column++).toString();
        visit.dateRecorded = query.value(column++).toString();
        visit.ancVisit = query.value(column++).toString();
        visit.referralStatus = query.value(column++).toString();
        visit.iptDose = query.value(column++).toString();
        visit.iron = query.value(column++).toString();
        visit.folicAcid = query.value(column++).toString();
        visit.freeLlin = query.value(column++).toString();
        visit.syphilis = query.value(column++).toString();
        visit.pmtctCode = query.value(column++).toString();
        visit.art = query.value(column++).toString();
        visits << visit;
    }
    return visits;
}

bool Database::deleteHMISRow(int id) {
    QSqlQuery query;
    query.prepare("DELETE FROM hmis WHERE id = :id");
    query.bindValue(":id", id);

    if (!query.exec()) {
        qWarning() << "Failed to delete HMIS row:" << query.lastError();
        return false;
    }

    return true;
}
