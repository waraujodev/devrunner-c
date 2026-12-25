#include <QtWidgets>
#include "atualizacoes.h"
#include "banco.h"
#include "processo.h"
#include "terminal.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonDocument>

// Codicons, Microsoft (CC BY 4.0), https://github.com/microsoft/vscode-codicons
static QIcon icone(char16_t codigo, QColor cor = QColor("#b4b8bf")) {
    static const auto familia = QFontDatabase::applicationFontFamilies(
        QFontDatabase::addApplicationFont(":/assets/codicons/codicon.ttf")).value(0);
    QFont fonte(familia);
    QIcon resultado;
    for (int tamanho : {16,20,24,32,40,48}) {
        QPixmap imagem(tamanho,tamanho);
        imagem.fill(Qt::transparent);
        QPainter pintura(&imagem);
        fonte.setPixelSize(tamanho);
        pintura.setFont(fonte);
        pintura.setPen(cor);
        pintura.drawText(imagem.rect(),Qt::AlignCenter,QString(QChar(codigo)));
        pintura.end();
        resultado.addPixmap(imagem);
    }
    return resultado;
}

static QIcon iconeProjeto(QString tipo) {
    if (tipo=="JAVA") return icone(0xec15,QColor("#f2a766"));
    if (tipo=="ANGULAR") return icone(0xeac4,QColor("#ed7888"));
    return icone(0xea85,QColor("#73c991"));
}

static QString cabecalhoLog(const QString &comando, const QString &pastaProjeto) {
    return "\x1b[36m> "+comando+"\x1b[0m\n\x1b[90m"+pastaProjeto+"\x1b[0m\n";
}

static QString resultadoLog(const QString &estado, const QVariant &codigo) {
    QString resultado = estado=="OK" ? "\x1b[32mExecução concluída com sucesso" :
                        estado=="INTERROMPIDO" ? "\x1b[33mExecução interrompida" :
                        "\x1b[31mExecução encerrada com erro";
    if (!codigo.isNull()) resultado += " (código "+codigo.toString()+")";
    return "\n"+resultado+"\x1b[0m\n";
}

static QString json(const QJsonObject &obj) {
    return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

static QString pasta(const QJsonObject &obj) {
    return obj["pasta"].toString();
}

static QString escolher(const QString &titulo, const QStringList &opcoes) {
    if (opcoes.isEmpty()) throw QString("Nenhuma opção disponível para %1.").arg(titulo);
    return QInputDialog::getItem(nullptr, titulo, "Selecione", opcoes, 0, false);
}

static QJsonObject detectar(const QString &caminho) {
    QDir dir(caminho);
    QStringList tipos;
    if (dir.exists("pom.xml")) tipos << "JAVA";
    if (dir.exists("package.json")) tipos << "ANGULAR";
    if (tipos.isEmpty()) tipos << "BAT";
    QString tipo = tipos.size() == 1 ? tipos.first() : escolher("Tipo", tipos);
    if (tipo.isEmpty()) return {};
    QJsonObject projeto{{"tipo", tipo}, {"pasta", QDir::toNativeSeparators(dir.absolutePath())},
                        {"nome", dir.dirName()}};
    if (tipo == "BAT") {
        auto nome = escolher("Arquivo BAT", dir.entryList({"*.bat"}, QDir::Files));
        if (nome.isEmpty()) return {};
        projeto["arquivoBat"] = nome;
        projeto["nome"] = nome;
    }
    return projeto;
}

static void validarJava(QString jdk, bool configuradoNoProjeto) {
    QString origem = configuradoNoProjeto ? "nas configurações do projeto" : "nas configurações gerais";
    if (jdk.isEmpty()) {
        jdk = qEnvironmentVariable("JAVA_HOME");
        origem = "na variável JAVA_HOME do Windows";
        if (jdk.isEmpty()) {
            if (!QStandardPaths::findExecutable("java.exe").isEmpty()) return;
            throw QString("Java não encontrado. O JAVA_HOME está vazio e o PATH não contém java.exe.\n\n"
                          "Em Configurações gerais → Padrões → Pasta do JDK, selecione a pasta que contém bin\\java.exe.");
        }
    }
    if (QFileInfo(QDir(jdk).filePath("bin/java.exe")).isFile()) return;

    const QString ajuste = configuradoNoProjeto
        ? "Feche a aba, clique com o botão direito no projeto e abra Configurações do projeto → Pasta do JDK."
        : "Abra Configurações gerais → Padrões → Pasta do JDK.";
    throw QString("Java não encontrado. O caminho definido %1 não contém bin\\java.exe.\n\n"
                  "Caminho informado: %2\n\n%3 Selecione a pasta raiz do JDK, sem incluir a subpasta bin.")
        .arg(origem, QDir::toNativeSeparators(jdk), ajuste);
}

static void validarArgumentos(QString texto) {
    if (texto.contains(QRegularExpression("[\\r\\n%!]")) || texto.count('"') % 2)
        throw QString("Argumentos com aspas incompletas ou caracteres inválidos.");
    texto.remove(QRegularExpression("\"[^\"]*\""));
    if (texto.contains(QRegularExpression("[&|<>^()]")))
        throw QString("Use aspas para argumentos com caracteres especiais.");
}

class ListaHistorico : public QListWidget {
    void mousePressEvent(QMouseEvent *evento) override {
        if (evento->button()==Qt::LeftButton && currentRow()>0 && itemAt(evento->pos())==currentItem()) {
            setCurrentRow(0);
            return;
        }
        QListWidget::mousePressEvent(evento);
    }
};

class ArvoreProjetos : public QTreeWidget {
public:
    std::function<void(QTreeWidgetItem*,QTreeWidgetItem*,int)> reposicionar;

    ArvoreProjetos() {
        setDragDropMode(QAbstractItemView::InternalMove);
        setDefaultDropAction(Qt::MoveAction);
        setDropIndicatorShown(true);
    }

protected:
    void startDrag(Qt::DropActions) override {
        // A janela aplica a movimentação após salvar a ordem no SQLite.
        QDrag arrasto(this);
        arrasto.setMimeData(model()->mimeData(selectedIndexes()));
        arrasto.exec(Qt::MoveAction);
    }

    void dropEvent(QDropEvent *evento) override {
        auto origem = currentItem();
        auto alvo = itemAt(evento->position().toPoint());
        auto raiz = invisibleRootItem();
        if (evento->source()!=this || !origem || alvo==origem) return;
        auto destino = raiz;
        int indice = raiz->childCount();
        if (alvo) {
            if (origem->parent() && !alvo->parent()) {
                destino = alvo;
                indice = destino->childCount();
            } else {
                if (bool(origem->parent())!=bool(alvo->parent())) return;
                if (alvo->parent()) destino = alvo->parent();
                indice = destino->indexOfChild(alvo);
                if (evento->position().y()>visualItemRect(alvo).center().y()) ++indice;
            }
        } else if (origem->parent()) return;
        if (destino==(origem->parent() ? origem->parent() : raiz) && destino->indexOfChild(origem)<indice)
            --indice;
        try {
            reposicionar(origem,destino,indice);
            evento->acceptProposedAction();
        } catch (const QString &erro) {
            QMessageBox::warning(this,"Mover",erro);
        }
    }
};

class AbasProjetos : public QTabWidget {
    QPointer<QWidget> pressionada;

    bool eventFilter(QObject *objeto, QEvent *evento) override {
        if (objeto==tabBar() && (evento->type()==QEvent::MouseButtonPress ||
                                 evento->type()==QEvent::MouseButtonRelease)) {
            auto mouse = static_cast<QMouseEvent*>(evento);
            if (mouse->button()==Qt::MiddleButton) {
                int indice = tabBar()->tabAt(mouse->position().toPoint());
                if (evento->type()==QEvent::MouseButtonPress) {
                    pressionada = widget(indice);
                } else {
                    bool fechar = pressionada && pressionada==widget(indice);
                    pressionada.clear();
                    if (fechar) emit tabCloseRequested(indice);
                }
                return true;
            }
        }
        return QTabWidget::eventFilter(objeto,evento);
    }

public:
    AbasProjetos() {
        setMovable(true);
        setUsesScrollButtons(true);
        tabBar()->installEventFilter(this);
        auto lista = new QToolButton;
        lista->setIcon(icone(0xeab4));
        lista->setToolTip("Abas abertas");
        lista->setAccessibleName("Abas abertas");
        lista->setPopupMode(QToolButton::InstantPopup);
        auto menu = new QMenu(lista);
        lista->setMenu(menu);
        setCornerWidget(lista,Qt::TopRightCorner);
        connect(menu,&QMenu::aboutToShow,this,[this,menu] {
            menu->clear();
            for (int i=0;i<count();++i) {
                auto pagina = widget(i);
                auto acao = menu->addAction(tabIcon(i),tabText(i).replace("&","&&"),pagina,
                                            [this,pagina]{ setCurrentWidget(pagina); });
                acao->setCheckable(true);
                acao->setChecked(i==currentIndex());
                acao->setToolTip(tabToolTip(i));
            }
        });
        menu->setToolTipsVisible(true);
        lista->hide();
        connect(this,&QTabWidget::currentChanged,this,[lista](int indice){ lista->setVisible(indice>=0); });
    }
};

class PaginaProjeto : public QWidget {
public:
    QDir dir;
    QComboBox *opcoes = new QComboBox(this);
    QLineEdit *args = new QLineEdit(this);

    void carregarScripts(const QString &script) {
        opcoes->clear();
        QFile pacote(dir.filePath("package.json"));
        if (pacote.open(QIODevice::ReadOnly))
            opcoes->addItems(QJsonDocument::fromJson(pacote.readAll()).object()["scripts"].toObject().keys());
        opcoes->setCurrentText(script);
    }
};

class Janela : public QMainWindow {
    Banco banco;
    ArvoreProjetos *arvore = new ArvoreProjetos;
    AbasProjetos *abas = new AbasProjetos;
    QMap<int, Processo*> motores;
    QLabel *resumoLogs = new QLabel;

    void atualizarResumoLogs() {
        resumoLogs->hide();
        auto pagina = abas->currentWidget();
        if (!pagina) return;
        auto historico = pagina->findChild<QListWidget*>("historico");
        if (!historico) return;
        try {
            if (!banco.configuracao()["logsNaBarraStatus"].toBool(true)) return;
        } catch (const QString &erro) {
            statusBar()->showMessage(erro,5000);
            return;
        }

        // A primeira linha representa o terminal ao vivo.
        const int quantidade = historico->count()-1;
        qint64 bytes = 0;
        for (int i=1;i<historico->count();++i)
            bytes += QFileInfo(historico->item(i)->data(Qt::UserRole).toString()).size();

        const bool excedido = quantidade>500 || bytes>200LL*1024*1024;
        const QStringList unidades{"B","KB","MB","GB","TB"};
        double tamanho = double(bytes);
        int unidade = 0;
        while (tamanho>=1024 && unidade<unidades.size()-1) {
            tamanho /= 1024;
            ++unidade;
        }
        QLocale pt(QLocale::Portuguese,QLocale::Brazil);
        auto valor = pt.toString(tamanho,'f',unidade && tamanho<100 ? 1 : 0);
        if (valor.endsWith(",0")) valor.chop(2);
        auto espaco = valor+" "+unidades.at(unidade);
        auto numero = pt.toString(quantidade);
        resumoLogs->setText((excedido ? QString("⚠ ") : QString())+numero+" · "+espaco);
        resumoLogs->setStyleSheet(excedido ? "color: #f2c55c;" : "");
        resumoLogs->setToolTip("Logs do projeto: "+numero+(quantidade==1 ? " execução" : " execuções")+
                               " · "+espaco+(excedido ? " (considere limpar o histórico)" : ""));
        resumoLogs->show();
    }

    QPushButton *botao(QBoxLayout *layout, QString nome, std::function<void()> acao) {
        auto *b = new QPushButton(nome);
        if (nome=="Executar") {
            b->setObjectName("executar");
            b->setIcon(icone(0xeb2c,Qt::white));
        } else if (nome=="Parar") b->setIcon(icone(0xead7,QColor("#ef727c")));
        else if (nome=="Limpar tela") b->setIcon(icone(0xeabf));
        else if (nome=="Nova collection") b->setIcon(icone(0xea80));
        else if (nome=="Adicionar projeto") b->setIcon(icone(0xea60));
        layout->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, acao] {
            try { acao(); }
            catch (const QString &erro) { QMessageBox::warning(this, "DevRunnerc", erro); }
        });
        return b;
    }

    int selecionado() const {
        auto item = arvore->currentItem();
        if (!item) throw QString("Selecione uma collection ou um projeto.");
        return item->data(0, Qt::UserRole).toInt();
    }

    void carregar() {
        QSignalBlocker bloquear(arvore);
        arvore->clear();
        QMap<int,QTreeWidgetItem*> grupos;
        auto q = banco.consultar("SELECT id,pai,dados FROM itens ORDER BY pai,json_extract(dados,'$.ordem'),id");
        while (q.next()) {
            int id = q.value(0).toInt();
            auto dados = QJsonDocument::fromJson(q.value(2).toByteArray()).object();
            auto *item = new QTreeWidgetItem(QStringList{dados["nome"].toString()});
            item->setData(0, Qt::UserRole, id);
            if (q.value(1).isNull()) {
                arvore->addTopLevelItem(item);
                item->setIcon(0,icone(0xea83,QColor("#e6b76f")));
                grupos[id] = item;
                item->setExpanded(!dados["recolhida"].toBool());
            } else {
                grupos.value(q.value(1).toInt())->addChild(item);
                item->setIcon(0,iconeProjeto(dados["tipo"].toString()));
                item->setToolTip(0, pasta(dados));
            }
        }
    }

    void cadastrar(bool projeto) {
        QVariant pai;
        QJsonObject obj;
        if (projeto) {
            selecionado();
            auto item = arvore->currentItem();
            pai = (item->parent() ? item->parent() : item)->data(0, Qt::UserRole);
            const auto dir = QFileDialog::getExistingDirectory(this, "Pasta do projeto");
            if (dir.isEmpty()) return;
            obj = detectar(dir);
            if (obj.isEmpty()) return;
        }
        auto nome = QInputDialog::getText(this, "Cadastro", "Nome", QLineEdit::Normal,
                                          obj["nome"].toString()).trimmed();
        if (nome.isEmpty()) return;
        obj["nome"] = nome;
        if (projeto) {
            obj["dataCadastro"] = QDateTime::currentDateTime().toString(Qt::ISODate);
            auto repetido = banco.consultar("SELECT id FROM itens WHERE lower(json_extract(dados,'$.pasta'))=lower(?) AND lower(coalesce(json_extract(dados,'$.arquivoBat'),''))=lower(?)",
                                           {pasta(obj),obj["arquivoBat"].toString("")});
            if (repetido.next()) throw QString("Projeto já cadastrado.");
        }
        auto ordem = banco.consultar("SELECT coalesce(max(json_extract(dados,'$.ordem')),-1)+1 FROM itens WHERE pai IS ?",{pai});
        ordem.next();
        obj["ordem"] = ordem.value(0).toInt();
        ordem.finish();
        banco.consultar("INSERT INTO itens(pai,dados) VALUES(?,?)",{pai,json(obj)});
        carregar();
    }

    void mover(int passo) {
        selecionado();
        auto item = arvore->currentItem();
        auto grupo = item->parent() ? item->parent() : arvore->invisibleRootItem();
        auto destino = grupo;
        if (!passo) {
            if (!item->parent()) throw QString("Escolha um projeto.");
            QStringList nomes;
            for (int i=0;i<arvore->topLevelItemCount();++i)
                nomes << QString::number(i+1)+" - "+arvore->topLevelItem(i)->text(0);
            auto escolha = escolher("Mover para collection",nomes);
            if (escolha.isEmpty()) return;
            destino = arvore->topLevelItem(nomes.indexOf(escolha));
        }
        int atual = grupo->indexOfChild(item);
        int novo = passo ? atual+passo : destino->childCount();
        if (passo && (novo<0 || novo>=grupo->childCount())) return;
        reposicionar(item,destino,novo);
    }

    void reposicionar(QTreeWidgetItem *item, QTreeWidgetItem *destino, int novo) {
        auto grupo = item->parent() ? item->parent() : arvore->invisibleRootItem();
        int atual = grupo->indexOfChild(item);
        if (grupo==destino && atual==novo) return;
        bool expandido = item->isExpanded();
        if (!banco.db.transaction()) throw banco.db.lastError().text();
        try {
            QSignalBlocker bloquear(arvore);
            grupo->takeChild(atual);
            destino->insertChild(qMin(novo,destino->childCount()),item);
            if (grupo!=destino)
                banco.consultar("UPDATE itens SET pai=? WHERE id=?",{destino->data(0,Qt::UserRole),item->data(0,Qt::UserRole)});
            auto salvarOrdem = [this](QTreeWidgetItem *pai) {
                for (int i=0;i<pai->childCount();++i)
                    banco.consultar("UPDATE itens SET dados=json_set(dados,'$.ordem',?) WHERE id=?",
                                    {i,pai->child(i)->data(0,Qt::UserRole)});
            };
            salvarOrdem(destino);
            if (grupo!=destino) salvarOrdem(grupo);
            if (!banco.db.commit()) throw banco.db.lastError().text();
            if (!item->parent()) item->setExpanded(expandido);
            bloquear.unblock();
            if (item->parent()) destino->setExpanded(true);
            arvore->setCurrentItem(item);
        } catch (...) {
            banco.db.rollback();
            carregar();
            throw;
        }
    }

    void alterar(bool excluir) {
        int id = selecionado();
        auto item = arvore->currentItem();
        QList<int> ids{id};
        for (int i = 0; i < item->childCount(); ++i)
            ids << item->child(i)->data(0,Qt::UserRole).toInt();
        auto obj = banco.dados(id);
        if (excluir) {
            for (auto chave : ids)
                if (motores.contains(chave)) throw QString("Feche as abas do projeto antes de excluir.");
            if (QMessageBox::question(this,"Excluir","Excluir o cadastro e seu histórico, incluindo os projetos da collection selecionada?",
                                      QMessageBox::Yes | QMessageBox::No,QMessageBox::No) != QMessageBox::Yes) return;
            banco.consultar("DELETE FROM itens WHERE id=?", {id});
        } else {
            auto nome = QInputDialog::getText(this,"Renomear","Nome",QLineEdit::Normal,obj["nome"].toString()).trimmed();
            if (nome.isEmpty()) return;
            obj["nome"] = nome;
            banco.salvar(id,obj);
            if (motores.contains(id)) abas->setTabText(abas->indexOf(qobject_cast<QWidget*>(motores[id]->parent())),nome);
        }
        carregar();
    }

    static QStringList objetivosMaven() {
        return {"CLEAN","VALIDATE","COMPILE","TEST","PACKAGE","VERIFY","INSTALL","SITE","DEPLOY"};
    }

    static QString fasesMaven(const QJsonObject &dados) {
        const auto marcados = dados["mavenObjetivos"].toArray();
        QStringList fases;
        for (const auto &objetivo : objetivosMaven())
            if (marcados.contains(objetivo)) fases << objetivo.toLower();
        if (fases.isEmpty()) return {};
        if (dados["mavenPularTestes"].toBool()) fases << "-DskipTests";
        return fases.join(' ');
    }

    void configurarMaven(QWidget *painel, int id, const QJsonObject &dados, Processo *motor,
                         std::function<void(QString)> executar) {
        auto layout = new QVBoxLayout(painel);
        layout->setContentsMargins(0,0,0,0);
        auto jar = botao(layout,"Executar JAR",[executar]{ executar("Executar JAR"); });
        auto rodar = botao(layout,"Executar fases Maven",[executar]{ executar("Fases Maven"); });
        rodar->setIcon(icone(0xeab3));
        auto pular = new QCheckBox("Pular testes  (-DskipTests)");
        pular->setChecked(dados["mavenPularTestes"].toBool());
        layout->addWidget(pular);
        auto lista = new QListWidget;
        lista->setSelectionMode(QAbstractItemView::NoSelection);
        lista->setMinimumHeight(110);
        layout->addWidget(lista);
        const auto objetivos = objetivosMaven();
        for (const auto &objetivo : objetivos) {
            auto item = new QListWidgetItem(objetivo.toLower(),lista);
            item->setCheckState(dados["mavenObjetivos"].toArray().contains(objetivo) ? Qt::Checked : Qt::Unchecked);
        }
        auto atualizarBotoes = [=] {
            jar->setEnabled(!motor->ativo());
            bool selecionado = false;
            for (int i=0;i<lista->count();++i)
                if (lista->item(i)->checkState()==Qt::Checked) selecionado = true;
            rodar->setEnabled(!motor->ativo() && selecionado);
        };
        auto mostrarComando = [=](const QJsonObject &projeto) {
            auto fases = fasesMaven(projeto);
            rodar->setToolTip(fases.isEmpty() ? "Selecione as fases Maven" : "mvn "+fases);
        };
        auto salvar = [=,this] {
            try {
                auto projeto = banco.dados(id);
                QJsonArray selecionados;
                for (int i=0;i<lista->count();++i)
                    if (lista->item(i)->checkState()==Qt::Checked) selecionados.append(objetivos.at(i));
                projeto["mavenObjetivos"] = selecionados;
                projeto["mavenPularTestes"] = pular->isChecked();
                banco.salvar(id,projeto);
                mostrarComando(projeto);
                atualizarBotoes();
            } catch (const QString &erro) {
                rodar->setEnabled(false);
                QMessageBox::warning(this,"Erro ao salvar opções Maven",erro);
            }
        };
        connect(lista,&QListWidget::itemChanged,painel,salvar);
        connect(pular,&QCheckBox::toggled,painel,salvar);
        connect(motor,&Processo::iniciou,painel,atualizarBotoes);
        connect(motor,&Processo::terminou,painel,atualizarBotoes);
        mostrarComando(dados);
        atualizarBotoes();
    }

    static QStringList pastasDist(const QDir &dir) {
        QDirIterator arquivos(dir.filePath("dist"),{"index.html"},QDir::Files,QDirIterator::Subdirectories);
        QStringList pastas;
        while (arquivos.hasNext())
            pastas << dir.relativeFilePath(QFileInfo(arquivos.next()).absolutePath());
        pastas.sort();
        return pastas;
    }

    static QString comandoNpm(QString passo, const QJsonObject &dados, const QString &dist) {
        QString comando;
        if (passo=="INSTALL") {
            comando = "npm install";
            auto sockets = dados["installMaxsockets"].toString();
            if (!sockets.isEmpty()) comando += " --maxsockets "+QString::number(sockets.toInt());
            comando += " "+dados["installOpts"].toString();
        } else if (passo=="BUILD") {
            comando = "npm run build "+dados["buildOpts"].toString();
        } else if (passo=="SERVE") {
            if (dist.isEmpty() || dist.contains('%')) throw QString("Pasta dist inválida.");
            comando = "serve -s \""+dist+"\"";
            auto porta = dados["servePort"].toString();
            if (!porta.isEmpty()) comando += " -l "+QString::number(porta.toInt());
            comando += " "+dados["serveOpts"].toString();
        } else throw QString("Etapa npm inválida.");
        validarArgumentos(comando);
        return comando.trimmed();
    }

    void configurarNpm(QWidget *painel, int id, const QJsonObject &obj, Processo *motor,
                       std::function<void(QString)> executar) {
        auto layout = new QVBoxLayout(painel);
        layout->setContentsMargins(0,0,0,0);
        auto rodar = botao(layout,"Executar etapas npm",[=]{ executar("npm"); });
        auto campos = new QWidget;
        auto formulario = new QFormLayout(campos);
        formulario->setContentsMargins(0,0,0,0);
        layout->addWidget(campos);
        QList<QCheckBox*> etapas;
        for (QString nome : {"Install","Build","Serve"}) {
            auto caixa = new QCheckBox(nome);
            caixa->setChecked(obj["npmPassos"].toArray().contains(nome.toUpper()));
            etapas << caixa;
            if (nome=="Build") {
                formulario->addRow(caixa);
                continue;
            }
            const bool install = nome=="Install";
            QString chave = install ? "installMaxsockets" : "servePort";
            auto campo = new QLineEdit(obj[chave].toString());
            campo->setPlaceholderText(install ? "maxsockets" : "porta");
            campo->setAccessibleName(campo->placeholderText());
            formulario->addRow(caixa,campo);
            connect(campo,&QLineEdit::editingFinished,painel,[=,this] {
                if (!campo->isModified()) return;
                auto valor = campo->text().trimmed();
                try {
                    auto dados = banco.dados(id);
                    int limite = install ? 1000 : 65535;
                    if (!valor.isEmpty() && (valor.toInt()<1 || valor.toInt()>limite)) {
                        campo->setText(dados[chave].toString());
                        throw QString("Informe um valor entre 1 e %1 ou deixe o campo vazio.").arg(limite);
                    }
                    dados[chave] = valor;
                    banco.salvar(id,dados);
                    campo->setText(valor);
                } catch (const QString &erro) { QMessageBox::warning(this,"npm",erro); }
            });
        }
        auto versao = new QLineEdit;
        versao->setPlaceholderText("Versão do serve (latest)");
        layout->addWidget(versao);
        auto instalar = botao(layout,"Instalar serve global",[=,this] {
            auto valor = versao->text().trimmed();
            if (valor.isEmpty()) valor = "latest";
            if (!QRegularExpression("^[0-9A-Za-z.~-]+$").match(valor).hasMatch())
                throw QString("Versão do serve inválida.");
            auto comando = "npm install -g serve@"+valor;
            if (QMessageBox::question(this,"Instalação global","Executar "+comando+"?")==QMessageBox::Yes)
                executar(comando);
        });
        auto selecionados = [etapas] {
            QJsonArray passos;
            for (auto caixa : etapas)
                if (caixa->isChecked()) passos.append(caixa->text().toUpper());
            return passos;
        };
        auto atualizar = [=] {
            rodar->setEnabled(!motor->ativo() && !selecionados().isEmpty());
            instalar->setEnabled(!motor->ativo());
            campos->setEnabled(!motor->ativo());
        };
        for (auto caixa : etapas) {
            connect(caixa,&QCheckBox::toggled,painel,[=,this] {
                try {
                    auto dados = banco.dados(id);
                    dados["npmPassos"] = selecionados();
                    banco.salvar(id,dados);
                    atualizar();
                } catch (const QString &erro) {
                    QSignalBlocker bloquear(caixa);
                    caixa->toggle();
                    QMessageBox::warning(this,"npm",erro);
                }
            });
        }
        connect(motor,&Processo::iniciou,painel,atualizar);
        connect(motor,&Processo::terminou,painel,atualizar);
        atualizar();
    }

    void abrir(int id) {
        auto obj = banco.dados(id);
        auto tipo = obj["tipo"].toString();
        if (tipo.isEmpty()) return;
        if (motores.contains(id)) {
            abas->setCurrentWidget(qobject_cast<QWidget*>(motores[id]->parent()));
            return;
        }
        auto pagina = new PaginaProjeto;
        pagina->setProperty("id",id);
        auto motor = new Processo(pagina);
        motores[id] = motor;
        auto coluna = new QVBoxLayout(pagina);
        coluna->setContentsMargins(0,0,0,0);
        auto area = new QSplitter;
        auto lateral = new QWidget;
        lateral->setObjectName("painel");
        lateral->setAttribute(Qt::WA_StyledBackground);
        auto painel = new QVBoxLayout(lateral);
        auto titulo = new QLabel("Ações");
        titulo->setObjectName("titulo");
        painel->addWidget(titulo);
        auto comandos = new QWidget;
        auto linha = new QVBoxLayout(comandos);
        linha->setContentsMargins(0,0,0,0);
        painel->addWidget(comandos);
        auto opcoes = pagina->opcoes;
        auto args = pagina->args;
        args->setPlaceholderText("Argumentos");
        linha->addWidget(opcoes);
        linha->addWidget(args);
        pagina->dir = QDir(pasta(obj));
        if (tipo == "BAT") {
            opcoes->addItem(obj["arquivoBat"].toString());
            args->setText(obj["argumentosBat"].toString());
        } else if (tipo == "JAVA") {
            opcoes->addItem("spring-boot:run");
        } else {
            pagina->carregarScripts(obj["npmScript"].toString());
            args->setPlaceholderText("Porta do script npm (opcional)");
            args->setText(obj["npmScriptPorta"].toString());
        }
        auto terminal = new QPlainTextEdit;
        terminal->setReadOnly(true);
        terminal->setLineWrapMode(QPlainTextEdit::NoWrap);
        terminal->setMaximumBlockCount(20000);
        terminal->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        auto painelLogs = new QWidget;
        auto listaLogs = new QVBoxLayout(painelLogs);
        listaLogs->setContentsMargins(0,0,0,0);
        auto historico = new ListaHistorico;
        historico->setObjectName("historico");
        historico->setWordWrap(true);
        listaLogs->addWidget(historico);
        painel->addWidget(painelLogs);
        painel->addStretch();
        area->addWidget(terminal);
        area->addWidget(lateral);
        area->setStretchFactor(0,1);
        area->setSizes({640,280});
        auto ferramentas = new QToolBar(pagina);
        ferramentas->setOrientation(Qt::Vertical);
        ferramentas->setToolButtonStyle(Qt::ToolButtonIconOnly);
        ferramentas->setIconSize(QSize(20,20));
        ferramentas->setMovable(false);
        auto corpo = new QHBoxLayout;
        coluna->addLayout(corpo);
        corpo->addWidget(area);
        corpo->addWidget(ferramentas);
        bool iniciarNpm = tipo=="ANGULAR" && opcoes->count()==0;
        auto extrasProjeto = new QWidget(comandos);
        linha->addWidget(extrasProjeto);
        auto iniciar = new QWidget(comandos);
        linha->addWidget(iniciar);
        auto abrirPainel = [=](QString nome, bool extras) {
            bool logs = nome=="Histórico";
            if (!lateral->isHidden() && titulo->text()==nome) {
                lateral->hide();
                return;
            }
            lateral->show();
            titulo->setText(nome);
            comandos->setVisible(!logs);
            painelLogs->setVisible(logs);
            extrasProjeto->setVisible(extras);
            iniciar->setVisible(!extras);
            opcoes->setVisible(!extras);
            args->setVisible(tipo=="BAT" || (tipo=="ANGULAR" && !extras));
        };
        auto grupo = new QActionGroup(ferramentas);
        grupo->setExclusionPolicy(QActionGroup::ExclusionPolicy::ExclusiveOptional);
        auto ferramenta = [&](QString nome, char16_t codigo, bool extras=false) {
            auto acao = ferramentas->addAction(icone(codigo),nome,pagina,[=]{ abrirPainel(nome,extras); });
            acao->setCheckable(true);
            grupo->addAction(acao);
        };
        ferramenta("Ações",0xeb2c);
        if (tipo=="JAVA") ferramenta("Maven",0xeab3,true);
        if (tipo=="ANGULAR") ferramenta("npm",0xeb29,true);
        ferramenta("Histórico",0xea82);
        ferramentas->addAction(icone(0xeb51),"Configurações do projeto",pagina,[this,id]{
            try { preferencias(id); }
            catch (const QString &erro) { QMessageBox::warning(this,"Configurações do projeto",erro); }
        });
        lateral->hide();
        abrirPainel(iniciarNpm ? "npm" : "Ações",iniciarNpm);
        grupo->actions().at(iniciarNpm ? 1 : 0)->setChecked(true);
        auto atualizar = [=,this] {
            historico->clear();
            historico->addItem("Ao vivo");
            auto q = banco.consultar("SELECT inicio,estado,comando,log,codigo,id FROM execucoes WHERE projeto=? AND estado!='RODANDO' ORDER BY id DESC",{id});
            while (q.next()) {
                auto item = new QListWidgetItem(q.value(0).toString()+" | "+q.value(1).toString()+" "+q.value(4).toString()+"\n"+q.value(2).toString(),historico);
                item->setData(Qt::UserRole,q.value(3));
                item->setData(Qt::UserRole+1,q.value(2));
                item->setData(Qt::UserRole+2,q.value(1));
                item->setData(Qt::UserRole+3,q.value(4));
                item->setData(Qt::UserRole+4,q.value(5));
            }
            historico->setCurrentRow(0);
            if (abas->currentWidget()==pagina) atualizarResumoLogs();
        };
        atualizar();
        auto criarDocumento = [terminal] {
            auto documento = new QTextDocument(terminal);
            documento->setDocumentLayout(new QPlainTextDocumentLayout(documento));
            documento->setDefaultFont(terminal->font());
            return documento;
        };
        auto aoVivo = criarDocumento();
        aoVivo->setMaximumBlockCount(20000);
        terminal->setDocument(aoVivo);
        auto anterior = criarDocumento();
        auto linhasVisiveis = [terminal] {
            return qMax(1,terminal->viewport()->height()/terminal->fontMetrics().lineSpacing());
        };
        auto excluirLogs = [=,this](bool todos) {
            auto item = historico->currentItem();
            if (!todos && historico->currentRow()<=0) return;
            auto execucao = todos ? 0LL : item->data(Qt::UserRole+4).toLongLong();
            QString mensagem = todos
                ? "Apagar o histórico e os logs deste projeto? A execução em andamento será mantida."
                : "Apagar esta execução e seu log?\n\n"+item->text();
            if (QMessageBox::question(this,todos ? "Limpar histórico" : "Excluir execução",mensagem,
                                      QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes) return;
            try {
                int total = banco.excluirHistorico(id,execucao);
                statusBar()->showMessage(QString("Execuções removidas: %1").arg(total),4000);
            } catch (const QString &erro) {
                atualizar();
                throw erro;
            }
            atualizar();
        };
        auto excluir = botao(listaLogs,"Excluir execução",[=]{ excluirLogs(false); });
        auto limpar = botao(listaLogs,"Limpar histórico",[=]{ excluirLogs(true); });
        excluir->setEnabled(false);
        limpar->setEnabled(historico->count()>1);
        connect(historico,&QListWidget::currentRowChanged,pagina,[=](int indice){
            excluir->setEnabled(indice>0);
            limpar->setEnabled(historico->count()>1);
        });
        connect(historico,&QListWidget::currentRowChanged,pagina,[=](int indice){
            if (indice <= 0) {
                terminal->setDocument(aoVivo);
                return;
            }
            auto item = historico->item(indice);
            QFile log(item->data(Qt::UserRole).toString());
            anterior->clear();
            Terminal leitor;
            const int linhas = linhasVisiveis();
            leitor.escrever(anterior,cabecalhoLog(item->data(Qt::UserRole+1).toString(),pagina->dir.path()),linhas);
            leitor.escrever(anterior,log.open(QIODevice::ReadOnly) ? QString::fromLocal8Bit(log.readAll()) : "Log indisponível.",linhas);
            Terminal().escrever(anterior,resultadoLog(item->data(Qt::UserRole+2).toString(),item->data(Qt::UserRole+3)));
            terminal->setDocument(anterior);
        });
        auto cores = std::make_shared<Terminal>();
        connect(motor,&Processo::saida,pagina,[=](QString texto){
            cores->escrever(aoVivo,texto,linhasVisiveis());
            if (!historico->currentRow()) terminal->verticalScrollBar()->setValue(terminal->verticalScrollBar()->maximum());
        });
        auto pendentes = std::make_shared<QStringList>();
        auto iniciarComando = [=,this](QString comando, QString jdk, bool coresSpring) {
            const auto &dir = pagina->dir;
            if (motor->ativo()) throw QString("Já existe uma execução neste projeto.");
            if (!dir.exists()) throw QString("Pasta indisponível.");
            QString sub = banco.logs+"/"+QString::number(id);
            if (!QDir().mkpath(sub)) throw QString("Erro ao criar pasta de logs.");
            auto caminho = sub+"/"+QUuid::createUuid().toString(QUuid::WithoutBraces)+".log";
            auto q = banco.consultar("INSERT INTO execucoes(projeto,comando,log) VALUES(?,?,?)",{id,comando,caminho});
            motor->setProperty("execucao",q.lastInsertId());
            motor->setProperty("comando",comando);
            historico->setCurrentRow(0);
            aoVivo->clear();
            *cores = Terminal();
            cores->escrever(aoVivo,cabecalhoLog(comando,dir.path()),linhasVisiveis());
            if (!motor->iniciar(dir.absolutePath(),comando,caminho,jdk,coresSpring)) {
                emit motor->terminou(-1,"ERRO");
                throw QString("Falha ao iniciar processo ou criar log.");
            }
            statusBar()->showMessage(abas->tabText(abas->currentIndex())+" | "+dir.path()+" | "+comando);
        };
        auto proximo = [=] {
            auto comando = pendentes->takeFirst();
            if (comando.isEmpty()) {
                auto pastas = pastasDist(pagina->dir);
                if (pastas.size()!=1)
                    throw QString("O build precisa gerar uma única pasta com index.html em dist. Execute Serve separadamente para escolher a pasta.");
                comando = comandoNpm("SERVE",obj,pastas.first());
            }
            iniciarComando(comando,{},false);
        };
        connect(motor,&Processo::terminou,pagina,[=,this](int codigo,QString estado){
            if (estado!="OK" || codigo!=0) pendentes->clear();
            *cores = Terminal();
            emit motor->saida(resultadoLog(estado,codigo));
            try {
                banco.consultar("UPDATE execucoes SET fim=datetime('now','localtime'),codigo=?,estado=? WHERE id=?",
                                {codigo,estado,motor->property("execucao")});
                atualizar();
                if (abas->currentWidget()==pagina)
                    statusBar()->showMessage(abas->tabText(abas->currentIndex())+" | "+pagina->dir.path()+" | "+estado+" | "+motor->property("comando").toString());
                if (!pendentes->isEmpty()) proximo();
            } catch (const QString &erro) {
                pendentes->clear();
                QMessageBox::critical(this,"Execução",erro);
            }
        });
        auto executar = [=,this](QString opcao, bool painelNpm = false) {
            const auto &dir = pagina->dir;
            if (motor->ativo()) throw QString("Já existe uma execução neste projeto.");
            if (!dir.exists()) throw QString("Pasta indisponível.");
            auto dados = banco.dados(id);
            const auto padroes = banco.configuracao();
            auto efetivo = [&](QString chave, QString global) {
                auto valor = dados[chave].toString().trimmed();
                if (valor.isEmpty()) valor = padroes[global].toString().trimmed();
                if (valor.contains('"') || valor.contains('%') || valor.contains('\n') || valor.contains('\r'))
                    throw QString("Configuração inválida em ")+chave;
                return valor;
            };
            QString comando, jdk;
            auto parametros = args->isHidden() ? QString() : args->text().trimmed();
            validarArgumentos(parametros);
            if (tipo == "BAT") {
                if (QFileInfo(opcao).fileName()!=opcao || !opcao.endsWith(".bat",Qt::CaseInsensitive) ||
                    opcao.contains('%') || !dir.exists(opcao)) throw QString("Arquivo BAT inválido.");
                comando = "\".\\"+opcao+"\" "+parametros;
                dados["argumentosBat"] = parametros;
            } else if (tipo == "JAVA") {
                jdk = efetivo("jdk","jdkPadrao");
                auto mvn = efetivo("pastaMaven","pastaMaven");
                auto settings = efetivo("settingsXml","settingsXml");
                validarJava(jdk, !dados["jdk"].toString().trimmed().isEmpty());
                QString executavel = "mvn";
                if (opcao!="Executar JAR") {
                    if (!mvn.isEmpty()) {
                        if (!QFileInfo::exists(mvn+"/bin/mvn.cmd")) throw QString("Maven inválido.");
                        executavel = "\""+mvn+"\\bin\\mvn.cmd\"";
                    }
                    if (!settings.isEmpty()) {
                        if (!QFileInfo(settings).isFile()) throw QString("settings.xml inválido.");
                        executavel += " -s \""+settings+"\"";
                    }
                    executavel += " -Dstyle.color=always";
                }
                if (opcao == "Executar JAR") {
                    auto jar = escolher("JAR",QDir(dir.filePath("target")).entryList({"*.jar"},QDir::Files));
                    if (jar.isEmpty()) return;
                    if (jar.contains('%')) throw QString("Nome de JAR inválido.");
                    auto opts = efetivo("javaOpts","javaOptsPadrao");
                    validarArgumentos(opts);
                    comando = "java "+opts+" -jar \"target\\"+jar+"\"";
                } else if (opcao == "Fases Maven") {
                    const auto fases = fasesMaven(dados);
                    if (fases.isEmpty()) throw QString("Selecione pelo menos uma fase Maven.");
                    comando = executavel+" "+fases;
                } else comando = executavel+" spring-boot:run";
            } else if (painelNpm) {
                if (opcao!="npm") {
                    iniciarComando(opcao,{},false);
                    return;
                }
                const auto passos = dados["npmPassos"].toArray();
                QStringList fila;
                if (passos.contains("INSTALL")) fila << comandoNpm("INSTALL",dados,{});
                if (passos.contains("BUILD")) fila << comandoNpm("BUILD",dados,{});
                if (passos.contains("SERVE")) {
                    auto pastas = pastasDist(dir);
                    if (passos.contains("BUILD") && pastas.size()<=1) {
                        fila << QString();
                    } else {
                        if (pastas.isEmpty()) throw QString("Nenhum index.html em dist. Marque Build para gerar os arquivos.");
                        auto dist = pastas.size()==1 ? pastas.first() : escolher("Pasta dist",pastas);
                        if (dist.isEmpty()) return;
                        fila << comandoNpm("SERVE",dados,dist);
                    }
                }
                if (fila.isEmpty()) throw QString("Selecione uma etapa npm.");
                *pendentes = fila;
                proximo();
                return;
            } else {
                if (!QRegularExpression("^[a-zA-Z0-9:._@/-]+$").match(opcao).hasMatch())
                    throw QString("Script npm inválido.");
                comando = "npm run \""+opcao+"\"";
                if (!parametros.isEmpty()) {
                    if (parametros.toInt()<1 || parametros.toInt()>65535) throw QString("Porta inválida.");
                    comando += " -- --port "+QString::number(parametros.toInt());
                }
                dados["npmScriptPorta"] = parametros;
                dados["npmScript"] = opcao;
            }
            banco.salvar(id,dados);
            const bool coresSpring = tipo=="JAVA" && (opcao=="spring-boot:run" || opcao=="Executar JAR");
            iniciarComando(comando,jdk,coresSpring);
        };
        auto linhaInicio = new QVBoxLayout(iniciar);
        linhaInicio->setContentsMargins(0,0,0,0);
        botao(linhaInicio,"Executar",[=]{ executar(opcoes->currentText()); });
        if (tipo=="JAVA") {
            configurarMaven(extrasProjeto,id,obj,motor,executar);
        } else if (tipo=="ANGULAR") {
            configurarNpm(extrasProjeto,id,obj,motor,[executar](QString acao){ executar(acao,true); });
        }
        botao(linha,"Parar",[motor]{ motor->parar(); });
        botao(linha,"Limpar tela",[terminal,aoVivo,cores]{
            if (terminal->document()==aoVivo) *cores = Terminal();
            terminal->clear();
        });
        int indice = abas->addTab(pagina,iconeProjeto(tipo),obj["nome"].toString());
        abas->setTabToolTip(indice,pagina->dir.absolutePath());
        auto fechar = new QToolButton;
        fechar->setObjectName("fecharAba");
        fechar->setIcon(icone(0xea76));
        fechar->setIconSize(QSize(16,16));
        fechar->setFixedSize(20,20);
        fechar->setToolTip("Fechar aba");
        fechar->setAccessibleName("Fechar aba");
        fechar->setCursor(Qt::PointingHandCursor);
        abas->tabBar()->setTabButton(indice,QTabBar::RightSide,fechar);
        connect(fechar,&QToolButton::clicked,pagina,[this,pagina]{
            int atual = abas->indexOf(pagina);
            if (atual>=0) emit abas->tabCloseRequested(atual);
        });
        abas->setCurrentIndex(indice);
    }

    void preferencias(int id) {
        auto obj = id ? banco.dados(id) : banco.configuracao();
        if (id && !obj.contains("tipo")) throw QString("Selecione um projeto.");
        auto motor = motores.value(id);
        auto pagina = motor ? static_cast<PaginaProjeto*>(motor->parent()) : nullptr;
        auto tipo = obj["tipo"].toString();
        auto padroes = id ? banco.configuracao() : QJsonObject{};
        QDialog dialogo(this);
        dialogo.setWindowTitle(id ? obj["nome"].toString() : "Configurações gerais");
        dialogo.resize(620,300);
        auto form = new QFormLayout(&dialogo);
        QMap<QString,QLineEdit*> campos;
        QMap<QString,QCheckBox*> marcas;
        auto texto = [&](QString chave, QString titulo) {
            campos[chave] = new QLineEdit(obj[chave].toString());
            auto campo = campos[chave];
            if (id && tipo=="JAVA" && chave!="nome" && chave!="pasta") {
                QString global = chave=="jdk" || chave=="javaOpts" ? chave+"Padrao" : chave;
                auto padrao = padroes[global].toString().trimmed();
                campo->setPlaceholderText(padrao.isEmpty() ? "Usar padrão do ambiente" : "Padrão geral: "+padrao);
            }
            bool xml = chave=="settingsXml";
            if (!xml && chave!="jdk" && chave!="jdkPadrao" && chave!="pastaMaven" && chave!="pasta") {
                form->addRow(titulo,campo);
                return;
            }
            auto linha = new QHBoxLayout;
            linha->addWidget(campo);
            auto procurar = new QToolButton;
            procurar->setIcon(icone(xml ? 0xea7b : 0xeaf7));
            procurar->setToolTip("Selecionar "+titulo);
            procurar->setAccessibleName(procurar->toolTip());
            if (chave=="pasta" && motor && motor->ativo()) procurar->setEnabled(false);
            linha->addWidget(procurar);
            form->addRow(titulo,linha);
            connect(procurar,&QToolButton::clicked,&dialogo,[=,&dialogo] {
                auto inicio = campo->text().trimmed();
                auto escolhido = xml ? QFileDialog::getOpenFileName(&dialogo,"Selecionar settings.xml",inicio,"XML (*.xml)")
                                     : QFileDialog::getExistingDirectory(&dialogo,titulo,inicio);
                if (!escolhido.isEmpty()) campo->setText(QDir::toNativeSeparators(escolhido));
            });
        };
        auto marca = [&](QString chave, QString titulo) {
            marcas[chave] = new QCheckBox(titulo);
            marcas[chave]->setChecked(obj[chave].toBool(chave=="logsNaBarraStatus"));
            form->addRow(marcas[chave]);
        };
        if (id) {
            texto("nome","Nome");
            if (tipo!="BAT") {
                texto("pasta","Pasta do projeto");
                if (motor && motor->ativo()) {
                    campos["pasta"]->setReadOnly(true);
                    form->addRow(new QLabel("Pare a execução para alterar a pasta do projeto."));
                }
            }
        }
        if (!id || tipo=="JAVA") {
            texto(id?"jdk":"jdkPadrao","Pasta do JDK");
            texto("pastaMaven","Pasta do Maven");
            texto("settingsXml","settings.xml");
            texto(id?"javaOpts":"javaOptsPadrao","Opções da JVM");
            if (!id) marca("logsNaBarraStatus","Exibir logs na barra de status");
        } else if (obj["tipo"].toString()=="ANGULAR") {
            texto("installOpts","Opções de instalação");
            texto("buildOpts","Opções de build");
            texto("serveOpts","Opções do serve");
        } else texto("argumentosBat","Argumentos BAT");
        QDialogButtonBox botoes(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
        form->addRow(&botoes);
        connect(&botoes,&QDialogButtonBox::accepted,&dialogo,&QDialog::accept);
        connect(&botoes,&QDialogButtonBox::rejected,&dialogo,&QDialog::reject);
        bool mudouPasta = false;
        while (true) {
            if (dialogo.exec()!=QDialog::Accepted) return;
            try {
                mudouPasta = false;
                obj = id ? banco.dados(id) : banco.configuracao();
                for (auto it=campos.begin();it!=campos.end();++it) {
                    auto valor = it.value()->text().trimmed();
                    if (it.key()=="nome" && valor.isEmpty()) throw QString("Informe o nome do projeto.");
                    if (it.key()=="pasta" && valor!=pasta(obj)) {
                        if (motor && motor->ativo()) throw QString("Pare a execução antes de alterar a pasta.");
                        QDir diretorio(valor);
                        QString manifesto = tipo=="JAVA" ? "pom.xml" : "package.json";
                        if (!QDir::isAbsolutePath(valor) || !QFileInfo(diretorio.filePath(manifesto)).isFile())
                            throw QString("Selecione uma pasta que contenha ")+manifesto;
                        valor = QDir::toNativeSeparators(diretorio.absolutePath());
                        auto repetido = banco.consultar("SELECT id FROM itens WHERE id<>? AND lower(json_extract(dados,'$.pasta'))=lower(?) AND json_extract(dados,'$.tipo') IN ('JAVA','ANGULAR')",{id,valor});
                        if (repetido.next()) throw QString("Já existe um projeto nessa pasta.");
                        mudouPasta = valor!=pasta(obj);
                    }
                    if (it.key().endsWith("Opts") || it.key()=="javaOptsPadrao" || it.key()=="argumentosBat")
                        validarArgumentos(valor);
                    obj[it.key()] = valor;
                }
                for (auto it=marcas.begin();it!=marcas.end();++it) obj[it.key()] = it.value()->isChecked();
                if (id) banco.salvar(id,obj);
                else banco.configurar(obj);
                break;
            } catch (const QString &erro) {
                QMessageBox::warning(this,"Configurações",erro);
            }
        }
        if (id) {
            carregar();
            if (!pagina) return;
            auto indice = abas->indexOf(pagina);
            auto nome = obj["nome"].toString();
            abas->setTabText(indice,nome);
            if (mudouPasta) {
                pagina->dir = QDir(pasta(obj));
                abas->setTabToolTip(indice,pagina->dir.absolutePath());
                if (tipo=="ANGULAR") pagina->carregarScripts(pagina->opcoes->currentText());
            }
            if (tipo=="BAT") pagina->args->setText(obj["argumentosBat"].toString());
            if (pagina==abas->currentWidget()) {
                setWindowTitle("DevRunnerc — "+nome);
                auto resumo = nome+" | "+pasta(obj);
                if (motor->ativo()) resumo += " | "+motor->property("comando").toString();
                statusBar()->showMessage(resumo);
            }
        } else {
            atualizarResumoLogs();
        }
    }

    void manutencao(bool restaurar) {
        for (auto motor : motores)
            if (motor->ativo()) throw QString("Pare todas as execuções primeiro.");
        QJsonObject raiz;
        if (restaurar) {
            auto caminho = QFileDialog::getOpenFileName(this,"Restaurar backup",{},"JSON (*.json)");
            if (caminho.isEmpty()) return;
            raiz = banco.lerBackup(caminho);
        }
        QString mensagem = restaurar ? "Substituir os cadastros e configurações e apagar histórico e logs locais?" :
                                    "Apagar o histórico e os logs locais?";
        if (restaurar) {
            QStringList ausentes;
            for (auto grupo : raiz["colecoes"].toArray()) {
                for (auto item : grupo.toObject()["projetos"].toArray()) {
                    auto projeto = item.toObject();
                    if (!QFileInfo(pasta(projeto).trimmed()).isDir())
                        ausentes << projeto["nome"].toString();
                }
            }
            if (!ausentes.isEmpty()) {
                mensagem += QString("\n\nProjetos com pasta indisponível (%1): ").arg(ausentes.size())+
                            ausentes.mid(0,5).join(", ")+(ausentes.size()>5 ? "…" : "")+
                            ". Os cadastros serão restaurados mesmo assim.";
            }
        }
        if (QMessageBox::question(this,"Manutenção",mensagem,QMessageBox::Yes|QMessageBox::Cancel,
                                  QMessageBox::Cancel)!=QMessageBox::Yes) return;
        while (abas->count()) delete abas->widget(0);
        motores.clear();
        if (restaurar) banco.restaurar(raiz);
        else banco.limparLogs();
        carregar();
    }

    void closeEvent(QCloseEvent *evento) override {
        QStringList ativos;
        for (auto motor : motores)
            if (motor->ativo()) ativos << motor->property("comando").toString();
        if (!ativos.isEmpty() && QMessageBox::question(this,"Encerrar e sair",ativos.join("\n")+"\nEncerrar e sair?",
            QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes) {
            evento->ignore();
            return;
        }
        for (auto motor : motores) motor->parar();
        evento->accept();
    }

public:
    Janela() {
        setWindowTitle("DevRunnerc");
        resize(1120,700);
        auto divisor = new QSplitter;
        setCentralWidget(divisor);
        auto painel = new QWidget;
        painel->setObjectName("projetos");
        painel->setAttribute(Qt::WA_StyledBackground);
        auto lista = new QVBoxLayout(painel);
        divisor->addWidget(painel);
        divisor->addWidget(abas);
        divisor->setStretchFactor(1,1);
        painel->setMinimumWidth(210);
        divisor->setSizes({260,860});
        auto atividades = addToolBar("Atividades");
        addToolBar(Qt::LeftToolBarArea,atividades);
        atividades->setMovable(false);
        atividades->setIconSize(QSize(20,20));
        atividades->addAction(icone(0xeaf0),"Projetos",this,[painel]{
            painel->setVisible(painel->isHidden());
        });
        auto espaco = new QWidget;
        espaco->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Expanding);
        atividades->addWidget(espaco);
        arvore->setHeaderLabel("Projetos");
        arvore->reposicionar = [this](auto item,auto destino,int indice){ reposicionar(item,destino,indice); };
        auto salvarRecolhimento = [this](QTreeWidgetItem *item) {
            if (item->parent()) return;
            try {
                banco.consultar("UPDATE itens SET dados=json_set(dados,'$.recolhida',json(?)) WHERE id=?",
                                {item->isExpanded() ? "false" : "true",item->data(0,Qt::UserRole)});
            } catch (const QString &erro) {
                QSignalBlocker bloquear(arvore);
                item->setExpanded(!item->isExpanded());
                QMessageBox::warning(this,"Coleção",erro);
            }
        };
        connect(arvore,&QTreeWidget::itemExpanded,this,salvarRecolhimento);
        connect(arvore,&QTreeWidget::itemCollapsed,this,salvarRecolhimento);
        arvore->setContextMenuPolicy(Qt::CustomContextMenu);
        auto contexto = new QMenu(arvore);
        auto comando = [&](QString nome, std::function<void()> executar) {
            contexto->addAction(nome,this,[this,executar]{
                try { executar(); }
                catch (const QString &erro) { QMessageBox::warning(this,"DevRunnerc",erro); }
            });
        };
        botao(lista,"Nova collection",[this]{ cadastrar(false); });
        botao(lista,"Adicionar projeto",[this]{ cadastrar(true); });
        lista->addWidget(arvore);
        comando("Subir",[this]{ mover(-1); });
        comando("Descer",[this]{ mover(1); });
        comando("Mover",[this]{ mover(0); });
        comando("Renomear",[this]{ alterar(false); });
        comando("Excluir",[this]{ alterar(true); });
        comando("Configurações do projeto",[this]{ preferencias(selecionado()); });
        connect(arvore,&QTreeWidget::customContextMenuRequested,this,[=,this](QPoint ponto){
            auto item = arvore->itemAt(ponto);
            if (!item) return;
            arvore->setCurrentItem(item);
            contexto->exec(arvore->viewport()->mapToGlobal(ponto));
        });
        auto menu = new QMenu("Configurações gerais",this);
        auto ajustes = new QToolButton;
        ajustes->setIcon(icone(0xeb51));
        ajustes->setIconSize(QSize(20,20));
        ajustes->setToolTip(menu->title());
        ajustes->setMenu(menu);
        ajustes->setPopupMode(QToolButton::InstantPopup);
        atividades->addWidget(ajustes);
        auto acao = [&](QString titulo, std::function<void()> executar) {
            menu->addAction(titulo,this,[this,executar]{
                try { executar(); }
                catch (const QString &erro) { QMessageBox::warning(this,"DevRunnerc",erro); }
            });
        };
        acao("Padrões",[this]{ preferencias(0); });
        acao("Fazer backup",[this]{
            auto arquivo = QFileDialog::getSaveFileName(this,"Fazer backup","devrunnerc.json","JSON (*.json)");
            if (!arquivo.isEmpty()) banco.exportar(arquivo);
        });
        acao("Restaurar backup",[this]{ manutencao(true); });
        acao("Limpar logs e histórico",[this]{ manutencao(false); });
        auto atualizacoes = new Atualizacoes(this,[this]{
            for (auto motor : motores)
                if (motor->ativo()) return true;
            return false;
        });
        acao("Sobre e atualizações",[atualizacoes]{ atualizacoes->mostrar(); });
        connect(arvore,&QTreeWidget::itemClicked,this,[this](QTreeWidgetItem *item,int){
            try { abrir(item->data(0,Qt::UserRole).toInt()); }
            catch (const QString &erro) { QMessageBox::warning(this,"Projeto",erro); }
        });
        connect(abas,&QTabWidget::tabCloseRequested,this,[this](int indice){
            auto pagina = abas->widget(indice);
            int id = pagina->property("id").toInt();
            auto motor = motores.value(id);
            if (motor->ativo() && QMessageBox::question(this,"Encerrar e fechar a aba",motor->property("comando").toString()+"\nEncerrar?",
                QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes) return;
            motor->parar();
            motores.remove(id);
            abas->removeTab(indice);
            pagina->deleteLater();
        });
        connect(abas,&QTabWidget::currentChanged,this,[this](int i){
            atualizarResumoLogs();
            if (i<0) { setWindowTitle("DevRunnerc"); statusBar()->clearMessage(); return; }
            auto id = abas->widget(i)->property("id").toInt();
            setWindowTitle("DevRunnerc — "+abas->tabText(i));
            auto motor = motores.value(id);
            auto texto = abas->tabText(i)+" | "+pasta(banco.dados(id));
            if (motor && motor->ativo()) texto += " | "+motor->property("comando").toString();
            statusBar()->showMessage(texto);
        });
        statusBar()->addPermanentWidget(resumoLogs);
        statusBar()->addPermanentWidget(atualizacoes);
        statusBar()->addPermanentWidget(new QLabel("DevRunnerc " DEVRUNNER_VERSAO));
        carregar();
        atualizacoes->consultar();
    }
};

int main(int argc, char **argv) {
    QApplication app(argc,argv);
    app.setWindowIcon(QIcon(":/assets/icon.png"));
    app.setStyle("Fusion");
    QPalette cores;
    cores.setColor(QPalette::Window,QColor("#191a1c"));
    cores.setColor(QPalette::Base,QColor("#1e1f22"));
    cores.setColor(QPalette::Button,QColor("#2b2d30"));
    cores.setColor(QPalette::Highlight,QColor("#2e436e"));
    for (auto papel : {QPalette::WindowText,QPalette::Text,QPalette::ButtonText})
        cores.setColor(papel,QColor("#dfe1e5"));
    app.setPalette(cores);
    QFile tema(":/assets/tema.qss");
    if (tema.open(QIODevice::ReadOnly)) app.setStyleSheet(QString::fromUtf8(tema.readAll()));
    try {
        Janela janela;
        janela.show();
        return app.exec();
    } catch (const QString &erro) {
        QMessageBox::critical(nullptr,"DevRunnerc",erro);
        return 1;
    }
}
