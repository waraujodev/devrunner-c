#include "banco.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QDir>
#include <QDateTime>
#include <QSaveFile>

static void validar(QJsonObject obj, bool projeto) {
    auto nome = obj["nome"].toString().trimmed();
    if (nome.isEmpty() || nome.size()>200) throw QString("Nome inválido no backup.");
    if (!projeto) return;
    auto tipo = obj["tipo"].toString();
    if (!QStringList{"JAVA","ANGULAR","BAT"}.contains(tipo) || !QDir::isAbsolutePath(obj["pasta"].toString()))
        throw QString("Tipo ou pasta inválida em ")+nome;
    if (tipo=="BAT") {
        auto bat = obj["arquivoBat"].toString();
        if (bat!=QFileInfo(bat).fileName() || !bat.endsWith(".bat",Qt::CaseInsensitive))
            throw QString("Arquivo BAT inválido em ")+nome;
    }
    for (QString campo : {"installMaxsockets","npmScriptPorta","servePort"}) {
        QString valor = obj[campo].toString();
        if (!valor.isEmpty() && (valor.toInt()<1 || valor.toInt()>(campo=="installMaxsockets"?1000:65535)))
            throw QString("Valor inválido em ")+campo;
    }
    for (QString campo : {"mavenObjetivos","npmPassos"}) {
        QStringList permitidos = campo=="npmPassos" ? QStringList{"INSTALL","BUILD","SERVE"} :
            QStringList{"CLEAN","VALIDATE","COMPILE","TEST","PACKAGE","VERIFY","INSTALL","SITE","DEPLOY"};
        if (obj.contains(campo) && !obj[campo].isNull() && !obj[campo].isArray()) throw QString("Lista inválida em ")+campo;
        for (const auto valor : obj[campo].toArray())
            if (!permitidos.contains(valor.toString())) throw QString("Opção inválida em ")+campo;
    }
}

QJsonObject Banco::configuracao() {
    auto q = consultar("SELECT dados FROM preferencias");
    if (!q.next()) return {{"logsNaBarraStatus",true}};
    return QJsonDocument::fromJson(q.value(0).toByteArray()).object();
}

void Banco::configurar(const QJsonObject &obj) {
    consultar("INSERT OR REPLACE INTO preferencias VALUES(1,?)",{QString::fromUtf8(QJsonDocument(obj).toJson())});
}

void Banco::exportar(QString caminho) {
    QJsonArray colecoes;
    auto grupos = consultar("SELECT id FROM itens WHERE pai IS NULL ORDER BY json_extract(dados,'$.ordem'),id");
    while (grupos.next()) {
        int id = grupos.value(0).toInt();
        auto grupo = dados(id);
        QJsonArray projetos;
        auto filhos = consultar("SELECT id FROM itens WHERE pai=? ORDER BY json_extract(dados,'$.ordem'),id",{id});
        while (filhos.next()) {
            auto obj = dados(filhos.value(0).toInt());
            validar(obj,true);
            obj["ordem"] = int(projetos.size());
            projetos.append(obj);
        }
        grupo["projetos"] = projetos;
        grupo["ordem"] = int(colecoes.size());
        colecoes.append(grupo);
    }
    QJsonObject raiz{{"versao",1},{"geradoEm",QDateTime::currentDateTime().toString(Qt::ISODate)},
                     {"configuracao",configuracao()},{"colecoes",colecoes}};
    QSaveFile arquivo(caminho);
    auto bytes = QJsonDocument(raiz).toJson();
    if (!arquivo.open(QIODevice::WriteOnly) || arquivo.write(bytes)!=bytes.size() || !arquivo.commit())
        throw arquivo.errorString();
}

QJsonObject Banco::lerBackup(QString caminho) {
    QFile arquivo(caminho);
    if (!arquivo.open(QIODevice::ReadOnly)) throw arquivo.errorString();
    auto raiz = QJsonDocument::fromJson(arquivo.readAll()).object();
    auto colecoes = raiz["colecoes"].toArray();
    if (raiz["versao"].toInt()!=1 || !raiz["configuracao"].isObject() ||
        !raiz["colecoes"].isArray() || colecoes.size()>500) throw QString("Backup v1 inválido.");
    QSet<QString> cadastrados;
    for (auto valor : colecoes) {
        auto grupo = valor.toObject();
        validar(grupo,false);
        if (!grupo["projetos"].isArray()) throw QString("Lista de projetos inválida.");
        for (auto item : grupo["projetos"].toArray()) {
            auto obj = item.toObject();
            validar(obj,true);
            auto chave = QDir::cleanPath(obj["pasta"].toString()+"/"+obj["arquivoBat"].toString()).toCaseFolded();
            if (cadastrados.contains(chave)) throw QString("Projeto duplicado em ")+chave;
            cadastrados.insert(chave);
        }
    }
    return raiz;
}

void Banco::restaurar(const QJsonObject &raiz) {
    if (!db.transaction()) throw db.lastError().text();
    try {
        consultar("DELETE FROM itens");
        configurar(raiz["configuracao"].toObject());
        int ordem = 0;
        for (auto valor : raiz["colecoes"].toArray()) {
            auto grupo = valor.toObject();
            auto projetos = grupo.take("projetos").toArray();
            grupo["ordem"] = ordem++;
            auto pai = consultar("INSERT INTO itens(dados) VALUES(?)",{QString::fromUtf8(QJsonDocument(grupo).toJson())}).lastInsertId();
            int posicao = 0;
            for (auto item : projetos) {
                auto obj = item.toObject();
                obj["ordem"] = posicao++;
                consultar("INSERT INTO itens(pai,dados) VALUES(?,?)",{pai,QString::fromUtf8(QJsonDocument(obj).toJson())});
            }
        }
        if (!db.commit()) throw db.lastError().text();
    } catch (...) {
        db.rollback();
        throw;
    }
    limparLogs();
}

void Banco::limparLogs() {
    consultar("DELETE FROM execucoes WHERE estado!='RODANDO'");
    QDir raiz(logs);
    for (const auto &nome : raiz.entryList(QDir::Dirs|QDir::NoDotAndDotDot|QDir::NoSymLinks)) {
        if (nome.toInt()<=0) continue;
        QDir pasta(raiz.filePath(nome));
        for (const auto &log : pasta.entryList({"*.log"},QDir::Files|QDir::NoSymLinks))
            if (!pasta.remove(log)) throw QString("Não foi possível remover ")+log;
    }
}
