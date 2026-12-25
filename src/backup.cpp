#include "banco.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QDir>
#include <QDateTime>
#include <QSaveFile>
#include <QRegularExpression>

static QString campoTexto(const QJsonObject &obj, const QString &campo, int limite) {
    auto valor = obj.value(campo);
    if ((!valor.isUndefined() && !valor.isNull() && !valor.isString()) || valor.toString().size()>limite)
        throw QString("Campo inválido no backup: ")+campo;
    return valor.toString().trimmed();
}

static void validar(QJsonObject obj, bool projeto) {
    auto nome = obj["nome"].toString().trimmed();
    if (nome.isEmpty() || nome.size()>200) throw QString("Nome inválido no backup.");
    if (!projeto) return;
    auto tipo = obj["tipo"].toString();
    auto caminho = campoTexto(obj,"pasta",1000);
    if (!QStringList{"JAVA","ANGULAR","BAT"}.contains(tipo) || caminho.isEmpty() || !QDir::isAbsolutePath(caminho))
        throw QString("Tipo ou pasta inválida em ")+nome;
    if (tipo=="BAT") {
        auto bat = obj["arquivoBat"].toString();
        if (bat.size()>255 || bat.contains(QRegularExpression(R"([\\/:*?"<>|\x00-\x1f\x7f-\x9f])")) ||
            !bat.endsWith(".bat",Qt::CaseInsensitive))
            throw QString("Arquivo BAT inválido em ")+nome;
        auto argumentos = obj["argumentosBat"].toString();
        if (argumentos.contains(QRegularExpression(R"([&|<>()^%!\x00-\x1f\x7f-\x9f])")) || argumentos.count('"')%2)
            throw QString("Argumentos BAT inválidos em ")+nome;
    }
    for (QString campo : {"installMaxsockets","npmScriptPorta","servePort"}) {
        QString valor = campoTexto(obj,campo,10);
        if (!valor.isEmpty() && (!QRegularExpression("^[0-9]{1,6}$").match(valor).hasMatch() ||
            valor.toInt()<1 || valor.toInt()>(campo=="installMaxsockets"?1000:65535)))
            throw QString("Valor inválido em ")+campo;
    }
    for (QString campo : {"mavenObjetivos","npmPassos"}) {
        QStringList permitidos = campo=="npmPassos" ? QStringList{"INSTALL","BUILD","SERVE"} :
            QStringList{"CLEAN","VALIDATE","COMPILE","TEST","PACKAGE","VERIFY","INSTALL","SITE","DEPLOY"};
        if ((obj.contains(campo) && !obj[campo].isNull() && !obj[campo].isArray()) ||
            obj[campo].toArray().size()>(campo=="npmPassos"?10:20)) throw QString("Lista inválida em ")+campo;
        for (const auto valor : obj[campo].toArray())
            if (!permitidos.contains(valor.toString())) throw QString("Opção inválida em ")+campo;
    }
}

static QString dataLocalBackup(QString data);

static void validarBackup(const QJsonObject &raiz) {
    auto colecoes = raiz["colecoes"].toArray();
    if (raiz["versao"].toInt()!=1 || !raiz["configuracao"].isObject() || colecoes.isEmpty() || colecoes.size()>500)
        throw QString("O backup v1 exige configurações e de 1 a 500 coleções.");
    auto geral = raiz["configuracao"].toObject();
    for (QString campo : {"pastaMaven","settingsXml","jdkPadrao"}) campoTexto(geral,campo,1000);
    campoTexto(geral,"javaOptsPadrao",2000);
    QSet<QString> grupos, nomes, caminhos;
    for (auto valor : colecoes) {
        auto grupo = valor.toObject();
        validar(grupo,false);
        auto nomeGrupo = grupo["nome"].toString().trimmed().toCaseFolded();
        if (grupos.contains(nomeGrupo)) throw QString("Coleção repetida: ")+nomeGrupo;
        grupos.insert(nomeGrupo);
        if (!grupo["projetos"].isArray() || grupo["projetos"].toArray().size()>1000)
            throw QString("Lista de projetos inválida em ")+nomeGrupo;
        for (auto item : grupo["projetos"].toArray()) {
            auto obj = item.toObject();
            validar(obj,true);
            auto data = campoTexto(obj,"dataCadastro",40);
            if (!data.isEmpty()) dataLocalBackup(data);
            auto nome = obj["nome"].toString().trimmed().toCaseFolded();
            if (nomes.contains(nome)) throw QString("Projeto repetido: ")+nome;
            nomes.insert(nome);
            for (QString campo : {"arquivoBat","jdk","pastaMaven","settingsXml"}) campoTexto(obj,campo,1000);
            for (QString campo : {"argumentosBat","javaOpts","installOpts","buildOpts","serveOpts"}) campoTexto(obj,campo,2000);
            auto script = campoTexto(obj,"npmScript",100);
            if (!script.isEmpty() && !QRegularExpression("^[A-Za-z0-9:._@/-]+$").match(script).hasMatch())
                throw QString("Script npm inválido em ")+nome;
            auto chave = QDir::cleanPath(obj["pasta"].toString().trimmed());
            if (obj["tipo"]=="BAT") chave = QDir(chave).filePath(obj["arquivoBat"].toString());
            chave = chave.toCaseFolded();
            if (caminhos.contains(chave)) throw QString("Projeto duplicado em ")+chave;
            caminhos.insert(chave);
        }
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

static QString dataLocalBackup(QString data) {
    // O Electron usa LocalDateTime. Remova só o fuso, sem arredondar frações de segundo.
    static const QRegularExpression formato(R"(^(\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d(?:\.\d{1,9})?)(?:Z|[+-]\d\d:\d\d)?$)");
    auto resultado = formato.match(data);
    if (!resultado.hasMatch() || !QDateTime::fromString(resultado.captured(1).left(19)+"Z",Qt::ISODate).isValid())
        throw QString("Data de cadastro inválida: ")+data;
    return resultado.captured(1);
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
            if (!obj["dataCadastro"].toString().isEmpty())
                obj["dataCadastro"] = dataLocalBackup(obj["dataCadastro"].toString());
            obj["ordem"] = int(projetos.size());
            projetos.append(obj);
        }
        grupo["projetos"] = projetos;
        grupo["ordem"] = int(colecoes.size());
        colecoes.append(grupo);
    }
    QJsonObject raiz{{"versao",1},{"geradoEm",QDateTime::currentDateTime().toString("yyyy-MM-ddTHH:mm:ss.zzz")},
                     {"configuracao",configuracao()},{"colecoes",colecoes}};
    validarBackup(raiz);
    QSaveFile arquivo(caminho);
    auto bytes = QJsonDocument(raiz).toJson();
    if (!arquivo.open(QIODevice::WriteOnly) || arquivo.write(bytes)!=bytes.size() || !arquivo.commit())
        throw arquivo.errorString();
}

QJsonObject Banco::lerBackup(QString caminho) {
    QFile arquivo(caminho);
    if (!arquivo.open(QIODevice::ReadOnly)) throw arquivo.errorString();
    auto raiz = QJsonDocument::fromJson(arquivo.readAll()).object();
    validarBackup(raiz);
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
            grupo["nome"] = grupo["nome"].toString().trimmed();
            grupo["ordem"] = ordem++;
            auto pai = consultar("INSERT INTO itens(dados) VALUES(?)",{QString::fromUtf8(QJsonDocument(grupo).toJson())}).lastInsertId();
            int posicao = 0;
            for (auto item : projetos) {
                auto obj = item.toObject();
                obj["nome"] = obj["nome"].toString().trimmed();
                obj["pasta"] = QDir::toNativeSeparators(QDir::cleanPath(obj["pasta"].toString().trimmed()));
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
