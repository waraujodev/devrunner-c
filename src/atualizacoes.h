#pragma once
#include <QtWidgets>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <functional>

class Atualizacoes : public QPushButton {
    QSettings preferencias{QSettings::IniFormat,QSettings::UserScope,"DevRunnerc","atualizacoes"};
    QNetworkAccessManager rede;
    QNetworkReply *consulta = nullptr;
    QDialog *sobre;
    QLineEdit *repositorio;
    QLabel *estado;
    QPushButton *verificar;
    QPushButton *baixar;
    QUrl pagina;
    const bool portatil = qEnvironmentVariable("DEVRUNNERC_PORTATIL")=="1";
    std::function<bool()> emExecucao;
    std::unique_ptr<QTemporaryDir> temporario;
    QString instalador;
    QByteArray resumo;

    bool instalada() const {
        if (portatil) return false;
        QSettings registro("HKEY_CURRENT_USER\\Software\\DevRunnerc",QSettings::NativeFormat);
        auto caminho = registro.value("Instalacao").toString();
        return !caminho.isEmpty() && QFileInfo(caminho)==QFileInfo(QCoreApplication::applicationFilePath());
    }

    bool confere() const {
        QFile arquivo(instalador);
        if (!arquivo.open(QIODevice::ReadOnly)) return false;
        QCryptographicHash hash(QCryptographicHash::Sha256);
        return hash.addData(&arquivo) && hash.result().toHex()==resumo;
    }

    void instalar() {
        if (emExecucao()) {
            QMessageBox::information(window(),"Atualização","Pare as execuções dos projetos antes de atualizar.");
            return;
        }
        if (QMessageBox::question(window(),"Atualização do DevRunnerc",
            "Fechar o DevRunnerc e abrir o instalador da nova versão?",QMessageBox::Yes|QMessageBox::Cancel,
            QMessageBox::Cancel)!=QMessageBox::Yes) return;
        if (!confere()) {
            QMessageBox::warning(window(),"Atualização","O instalador mudou ou está indisponível. Verifique as atualizações novamente.");
            return;
        }
        if (!QProcess::startDetached(instalador,QStringList{},temporario->path())) {
            QMessageBox::warning(window(),"Atualização","Não foi possível iniciar o instalador.");
            return;
        }
        temporario->setAutoRemove(false);
        QCoreApplication::quit();
    }

    void transferir(const QString &arquivo, const QString &tag, const QJsonObject &pacote) {
        auto tamanho = pacote["size"].toInteger();
        auto digest = pacote["digest"].toString();
        if (!QRegularExpression("^sha256:[0-9a-f]{64}$").match(digest).hasMatch() ||
            tamanho<=0 || tamanho>512LL*1024*1024) {
            estado->setText("Pacote sem dados de integridade válidos. Consulte a versão no GitHub.");
            return;
        }
        temporario = std::make_unique<QTemporaryDir>(QDir::tempPath()+"/DevRunnerc-update-XXXXXX");
        if (!temporario->isValid()) {
            estado->setText("Não foi possível criar a pasta temporária.");
            return;
        }
        auto caminho = temporario->filePath(arquivo);
        QNetworkRequest pedido(QUrl("https://github.com/waraujodev/devrunner-c/releases/download/"+tag+"/"+arquivo));
        pedido.setTransferTimeout(60000);
        pedido.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::NoLessSafeRedirectPolicy);
        pedido.setRawHeader("User-Agent","DevRunnerc/" DEVRUNNER_VERSAO);
        verificar->setEnabled(false);
        repositorio->setEnabled(false);
        estado->setText("Baixando "+arquivo+"…");
        consulta = rede.get(pedido);
        auto destino = new QFile(caminho,consulta);
        consulta->setReadBufferSize(1024*1024);
        connect(consulta,&QNetworkReply::readyRead,this,[this,destino,tamanho] {
            auto bloco = consulta->readAll();
            if (!destino->isOpen() && !destino->open(QIODevice::WriteOnly|QIODevice::NewOnly)) {
                consulta->abort();
                return;
            }
            if (destino->pos()+bloco.size()>tamanho || destino->write(bloco)!=bloco.size()) {
                consulta->abort();
                return;
            }
            estado->setText(QString("Baixando atualização… %1%").arg(destino->pos()*100/tamanho));
        });
        connect(consulta,&QNetworkReply::finished,this,[this,destino,tamanho,digest,arquivo] {
            auto resposta = consulta;
            consulta = nullptr;
            resposta->deleteLater();
            verificar->setEnabled(true);
            repositorio->setEnabled(true);
            bool completo = resposta->error()==QNetworkReply::NoError && destino->isOpen() &&
                            destino->pos()==tamanho && destino->flush();
            destino->close();
            resumo = digest.mid(7).toLatin1();
            instalador = destino->fileName();
            if (!completo || !confere()) {
                instalador.clear();
                temporario.reset();
                estado->setText("Falha no download ou na verificação do pacote. Verifique novamente ou abra a versão no GitHub.");
                return;
            }
            estado->setText(arquivo+" verificado. Feche as execuções para instalar a atualização.");
            baixar->setText("Instalar atualização");
            setText("Instalar atualização");
            setToolTip("Fechar o DevRunnerc e abrir o instalador");
        });
    }

    QString origemSalva() const {
        return preferencias.value("repositorio","waraujodev/devrunner-c").toString();
    }

    static bool origemValida(const QString &origem) {
        static const QRegularExpression formato("^[a-zA-Z0-9-]+/[a-zA-Z0-9_][a-zA-Z0-9_.-]*$");
        return formato.match(origem).hasMatch();
    }

    void abrirDownload() {
        if (!instalador.isEmpty()) {
            instalar();
            return;
        }
        if (!pagina.isEmpty() && !QDesktopServices::openUrl(pagina))
            QMessageBox::warning(sobre,"Download","Não foi possível abrir o navegador.");
    }

    void receber(const QJsonObject &release, const QString &origem) {
        QString tag = release["tag_name"].toString();
        static const QRegularExpression formato("^v?([0-9]+[.][0-9]+[.][0-9]+)$");
        auto resultado = formato.match(tag);
        if (!resultado.hasMatch() || release["draft"].toBool() || release["prerelease"].toBool()) {
            estado->setText("A publicação precisa ser estável e usar uma versão como v0.1.1.");
            return;
        }
        QString numero = resultado.captured(1);
        auto versao = QVersionNumber::fromString(numero);
        if (versao.segmentCount()!=3) {
            estado->setText("Número de versão inválido.");
            return;
        }
        if (versao<=QVersionNumber::fromString(DEVRUNNER_VERSAO)) {
            estado->setText("Nenhuma versão mais recente disponível.");
            return;
        }
        QString arquivo = "DevRunnerc-"+numero+(portatil ? "-portable.exe" : "-setup.exe");
        QJsonObject pacote;
        for (auto item : release["assets"].toArray())
            if (item.toObject()["name"].toString()==arquivo) pacote = item.toObject();
        if (pacote.isEmpty()) {
            estado->setText("A versão "+numero+" ainda não contém o pacote "+arquivo+".");
            return;
        }
        pagina = QUrl("https://github.com/"+origem+"/releases/tag/"+tag);
        estado->setText(portatil ? "Baixe "+arquivo+" e feche o aplicativo antes de substituir o portátil."
                                 : "Baixe "+arquivo+" e feche o DevRunnerc antes de executar o instalador.");
        baixar->show();
        setText("Nova versão "+numero);
        show();
        if (instalada() && origem=="waraujodev/devrunner-c") transferir(arquivo,tag,pacote);
    }

public:
    Atualizacoes(QWidget *janela, std::function<bool()> ativo) : QPushButton(janela), emExecucao(ativo) {
        hide();
        setToolTip("Abrir a versão no GitHub");
        sobre = new QDialog(janela);
        sobre->setWindowTitle("Sobre e atualizações");
        sobre->resize(480,260);
        auto layout = new QVBoxLayout(sobre);
        layout->addWidget(new QLabel("DevRunnerc " DEVRUNNER_VERSAO +
                                     QString(portatil ? " • Portátil" : " • Windows x64")));
        layout->addWidget(new QLabel("Repositório público de versões do DevRunnerc no GitHub"));
        repositorio = new QLineEdit(origemSalva());
        repositorio->setPlaceholderText("proprietário/repositório");
        layout->addWidget(repositorio);
        auto aviso = new QLabel("O DevRunnerc consulta o GitHub ao abrir. Para mudar a origem ou desativar a consulta, edite ou esvazie o campo e clique em Verificar atualizações.");
        if (instalada()) aviso->setText(aviso->text()+" A edição instalada baixa o instalador oficial em segundo plano e pede confirmação antes de instalar.");
        aviso->setWordWrap(true);
        layout->addWidget(aviso);
        estado = new QLabel;
        estado->setTextFormat(Qt::PlainText);
        estado->setWordWrap(true);
        layout->addWidget(estado,1);
        auto linha = new QHBoxLayout;
        layout->addLayout(linha);
        verificar = new QPushButton("Verificar atualizações");
        baixar = new QPushButton("Abrir versão no GitHub");
        baixar->hide();
        linha->addWidget(verificar);
        linha->addWidget(baixar);
        connect(this,&QPushButton::clicked,this,&Atualizacoes::abrirDownload);
        connect(baixar,&QPushButton::clicked,this,&Atualizacoes::abrirDownload);
        connect(verificar,&QPushButton::clicked,this,[this]{
            auto origem = repositorio->text().trimmed();
            if (!origem.isEmpty() && !origemValida(origem)) {
                estado->setText("Informe o proprietário e o repositório separados por uma barra.");
                return;
            }
            preferencias.setValue("repositorio",origem);
            preferencias.sync();
            if (preferencias.status()!=QSettings::NoError) {
                estado->setText("Não foi possível salvar o repositório.");
                return;
            }
            consultar();
        });
    }

    void mostrar() {
        repositorio->setText(origemSalva());
        sobre->exec();
    }

    void consultar() {
        if (consulta) return;
        instalador.clear();
        temporario.reset();
        baixar->setText("Abrir versão no GitHub");
        setToolTip("Abrir a versão no GitHub");
        hide();
        baixar->hide();
        pagina.clear();
        auto origem = origemSalva();
        if (!origemValida(origem)) {
            estado->setText("Consulta automática desativada.");
            return;
        }
        verificar->setEnabled(false);
        repositorio->setEnabled(false);
        estado->setText("Consultando versões no GitHub…");
        QNetworkRequest pedido(QUrl("https://api.github.com/repos/"+origem+"/releases/latest"));
        pedido.setRawHeader("Accept","application/vnd.github+json");
        pedido.setRawHeader("User-Agent","DevRunnerc/" DEVRUNNER_VERSAO);
        pedido.setTransferTimeout(15000);
        pedido.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::SameOriginRedirectPolicy);
        consulta = rede.get(pedido);
        connect(consulta,&QNetworkReply::finished,this,[this,origem] {
            auto resposta = consulta;
            consulta = nullptr;
            resposta->deleteLater();
            verificar->setEnabled(true);
            repositorio->setEnabled(true);
            if (resposta->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()==404)
                estado->setText("Repositório público ou versão estável não encontrada.");
            else if (resposta->error()!=QNetworkReply::NoError)
                estado->setText("Falha ao consultar o GitHub. "+resposta->errorString());
            else receber(QJsonDocument::fromJson(resposta->readAll()).object(),origem);
        });
    }
};
