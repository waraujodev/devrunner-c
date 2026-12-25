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

int Banco::excluirHistorico(int projeto, qint64 execucao) {
    auto registros = consultar("SELECT id,log FROM execucoes WHERE projeto=? AND estado!='RODANDO' AND (?=0 OR id=?)",
                               {projeto,execucao,execucao});
    QDir pasta(QDir(logs).filePath(QString::number(projeto)));
    QMap<qint64,QString> arquivos;
    while (registros.next()) {
        arquivos.insert(registros.value(0).toLongLong(),registros.value(1).toString());
    }
    registros.finish();
    for (auto it=arquivos.cbegin();it!=arquivos.cend();++it) {
        QFileInfo arquivo(it.value());
        if (arquivo.exists()) {
            if (QFileInfo(pasta.absolutePath()).isSymLink() || arquivo.isSymLink() || arquivo.absolutePath()!=pasta.absolutePath() ||
                arquivo.suffix()!="log" || !QFile::remove(arquivo.absoluteFilePath()))
                throw QString("Não foi possível excluir o log: ")+arquivo.fileName();
        }
        consultar("DELETE FROM execucoes WHERE projeto=? AND id=? AND estado!='RODANDO'",
                  {projeto,it.key()});
    }
    return int(arquivos.size());
}

void Banco::salvar(int id, const QJsonObject &obj) {
    consultar("UPDATE itens SET dados=? WHERE id=?", {QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)), id});
}
