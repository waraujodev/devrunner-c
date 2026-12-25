#include "banco.h"
#include <QJsonDocument>
#include <QDir>

QSqlQuery Banco::consultar(const QString &sql, const QVariantList &args) {
    QSqlQuery q(db);
    if (!q.prepare(sql)) throw q.lastError().text();
    for (const auto &arg : args) q.addBindValue(arg);
    if (!q.exec()) throw q.lastError().text();
    return q;
}

Banco::Banco() {
    QDir dir(qEnvironmentVariable("APPDATA"));
    if (qEnvironmentVariableIsEmpty("APPDATA") || !dir.mkpath("DevRunner-C/logs") ||
        !dir.cd("DevRunner-C")) throw QString("Não foi possível criar a pasta de dados.");
    logs = dir.filePath("logs");
    trava = std::make_unique<QLockFile>(dir.filePath("app.lock"));
    if (!trava->tryLock()) throw QString("DevRunnerc já está aberto ou a pasta está bloqueada.");
    db = QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName(dir.filePath("devrunner.db"));
    if (!db.open()) throw db.lastError().text();
    consultar("PRAGMA foreign_keys=ON");
    auto versao = consultar("PRAGMA user_version");
    versao.next();
    int atual = versao.value(0).toInt();
    versao.finish();
    if (atual > 1) throw QString("Banco de uma versão mais recente.");
    if (!atual) {
        if (!db.transaction()) throw db.lastError().text();
        consultar("CREATE TABLE itens(id INTEGER PRIMARY KEY AUTOINCREMENT, pai INTEGER REFERENCES itens ON DELETE CASCADE, dados TEXT NOT NULL)");
        consultar("CREATE TABLE preferencias(id INTEGER PRIMARY KEY, dados TEXT NOT NULL)");
        consultar("CREATE TABLE execucoes(id INTEGER PRIMARY KEY, projeto INTEGER REFERENCES itens ON DELETE CASCADE, comando TEXT, inicio TEXT DEFAULT (datetime('now','localtime')), fim TEXT, estado TEXT DEFAULT 'RODANDO', codigo INTEGER, log TEXT)");
        consultar("PRAGMA user_version=1");
        if (!db.commit()) throw db.lastError().text();
    }
    consultar("UPDATE execucoes SET estado='INTERROMPIDO', fim=datetime('now','localtime') WHERE estado='RODANDO'");
}

QJsonObject Banco::dados(int id) {
    auto q = consultar("SELECT dados FROM itens WHERE id=?", {id});
    if (!q.next()) return {};
    return QJsonDocument::fromJson(q.value(0).toByteArray()).object();
}

void Banco::salvar(int id, const QJsonObject &obj) {
    consultar("UPDATE itens SET dados=? WHERE id=?", {QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)), id});
}
