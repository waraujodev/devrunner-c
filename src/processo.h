#pragma once
#include <QFile>
#include <QTimer>
#include <windows.h>

class Processo : public QObject {
    Q_OBJECT
public:
    explicit Processo(QObject *parent);
    ~Processo() override;
    bool iniciar(const QString &pasta, const QString &comando, const QString &log, const QString &jdk,
                 bool coresSpring);
    void parar();
    bool ativo() const { return processo != nullptr; }
signals:
    void iniciou();
    void saida(const QString &texto);
    void terminou(int codigo, QString estado);
private:
    void ler();
    void liberar();
    QTimer timer;
    QFile arquivo;
    HANDLE grupo = nullptr;
    HANDLE processo = nullptr;
    HANDLE leitura = nullptr;
    bool interrompido = false;
};
