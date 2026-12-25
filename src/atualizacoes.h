#pragma once
#include <QtWidgets>
#include <QNetworkAccessManager>
#include <QNetworkReply>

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

    QString origemSalva() const {
        return preferencias.value("repositorio","waraujodev/devrunner-c").toString();
    }

    static bool origemValida(const QString &origem) {
        static const QRegularExpression formato("^[a-zA-Z0-9-]+/[a-zA-Z0-9_][a-zA-Z0-9_.-]*$");
        return formato.match(origem).hasMatch();
    }

    void abrirDownload() {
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
        QString arquivo = "DevRunnerc-"+numero+"-portable.exe";
        if (portatil) {
            bool encontrado = false;
            for (auto item : release["assets"].toArray())
                if (item.toObject()["name"].toString()==arquivo) encontrado = true;
            if (!encontrado) {
                estado->setText("A versão "+numero+" ainda não contém o pacote "+arquivo+".");
                return;
            }
        }
        pagina = QUrl("https://github.com/"+origem+"/releases/tag/"+tag);
        estado->setText(portatil ? "Baixe "+arquivo+" e feche o aplicativo antes de substituir o portátil."
                                 : "Versão "+numero+" disponível. Abra a página para escolher o pacote.");
        baixar->show();
        setText("Nova versão "+numero);
        show();
    }

public:
    explicit Atualizacoes(QWidget *janela) : QPushButton(janela) {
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
