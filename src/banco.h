#pragma once
#include <QtSql>
#include <QJsonObject>
#include <QLockFile>
#include <memory>

class Banco {
public:
    Banco();
    QJsonObject configuracao();
    void configurar(const QJsonObject &obj);
    void exportar(QString caminho);
    QJsonObject lerBackup(QString caminho);
    void restaurar(const QJsonObject &raiz);
    void limparLogs();
    int excluirHistorico(int projeto, qint64 execucao = 0);
    QSqlQuery consultar(const QString &sql, const QVariantList &args = {});
    QJsonObject dados(int id);
    void salvar(int id, const QJsonObject &obj);
    QString logs;
    std::unique_ptr<QLockFile> trava;
    QSqlDatabase db;
};
