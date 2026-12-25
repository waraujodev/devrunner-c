#include <QtWidgets>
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

class Janela : public QMainWindow {
    Banco banco;
    QTreeWidget *arvore = new QTreeWidget;
    QTabWidget *abas = new QTabWidget;
    QMap<int, Processo*> motores;

    void botao(QBoxLayout *layout, QString nome, std::function<void()> acao) {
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
    }

    int selecionado() const {
        auto item = arvore->currentItem();
        if (!item) throw QString("Selecione uma collection ou um projeto.");
        return item->data(0, Qt::UserRole).toInt();
    }

    void carregar() {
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
        int id = selecionado();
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
        if (!banco.db.transaction()) throw banco.db.lastError().text();
        try {
            grupo->takeChild(atual);
            destino->insertChild(qMin(novo,destino->childCount()),item);
            if (!passo) banco.consultar("UPDATE itens SET pai=? WHERE id=?",{destino->data(0,Qt::UserRole),id});
            for (int i=0;i<destino->childCount();++i)
                banco.consultar("UPDATE itens SET dados=json_set(dados,'$.ordem',?) WHERE id=?",
                                {i,destino->child(i)->data(0,Qt::UserRole)});
            if (!banco.db.commit()) throw banco.db.lastError().text();
            destino->setExpanded(true);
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

    void abrir(int id) {
        auto obj = banco.dados(id);
        auto tipo = obj["tipo"].toString();
        if (tipo.isEmpty()) return;
        if (motores.contains(id)) {
            abas->setCurrentWidget(qobject_cast<QWidget*>(motores[id]->parent()));
            return;
        }
        auto pagina = new QWidget;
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
        auto opcoes = new QComboBox;
        auto itens = new QListView;
        opcoes->setView(itens);
        auto args = new QLineEdit;
        args->setPlaceholderText("Argumentos");
        linha->addWidget(opcoes);
        linha->addWidget(args);
        QDir dir(pasta(obj));
        if (tipo == "BAT") {
            opcoes->addItem(obj["arquivoBat"].toString());
            args->setText(obj["argumentosBat"].toString());
        } else if (tipo == "JAVA") {
            opcoes->addItems({"spring-boot:run","Fases Maven","Executar JAR"});
            args->setPlaceholderText("Fases Maven, ex. clean package");
            args->setText(obj["mavenObjetivos"].toVariant().toStringList().join(' ').toLower());
        } else {
            QFile pacote(dir.filePath("package.json"));
            if (pacote.open(QIODevice::ReadOnly))
                opcoes->addItems(QJsonDocument::fromJson(pacote.readAll()).object()["scripts"].toObject().keys());
            opcoes->setCurrentText(obj["npmScript"].toString());
            for (QString acao : {"Install","Build","Serve","Instalar serve global"})
                opcoes->addItem(acao,acao);
            args->setPlaceholderText("Porta do script npm (opcional)");
            args->setText(obj["npmScriptPorta"].toString());
        }
        auto terminal = new QPlainTextEdit;
        terminal->setReadOnly(true);
        terminal->setLineWrapMode(QPlainTextEdit::NoWrap);
        terminal->setMaximumBlockCount(20000);
        terminal->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        auto historico = new QListWidget;
        historico->setWordWrap(true);
        painel->addWidget(historico);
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
        int inicioExtras = tipo=="ANGULAR" ? opcoes->count()-4 : 1;
        auto abrirPainel = [=](QString nome, bool extras) {
            bool logs = nome=="Histórico";
            if (!lateral->isHidden() && titulo->text()==nome) {
                lateral->hide();
                return;
            }
            lateral->show();
            titulo->setText(nome);
            comandos->setVisible(!logs);
            historico->setVisible(logs);
            for (int i=0;i<opcoes->count();++i)
                itens->setRowHidden(i,(i>=inicioExtras)!=extras);
            if ((opcoes->currentIndex()>=inicioExtras)!=extras)
                opcoes->setCurrentIndex(extras ? inicioExtras : inicioExtras ? 0 : -1);
            args->setVisible(tipo=="BAT" || (tipo=="JAVA" ? extras : !extras));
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
        lateral->hide();
        abrirPainel(inicioExtras ? "Ações" : "npm",inicioExtras==0);
        grupo->actions().at(inicioExtras ? 0 : 1)->setChecked(true);
        auto atualizar = [=,this] {
            historico->clear();
            historico->addItem("Ao vivo");
            historico->setCurrentRow(0);
            auto q = banco.consultar("SELECT inicio,estado,comando,log,codigo FROM execucoes WHERE projeto=? ORDER BY id DESC",{id});
            while (q.next()) {
                auto item = new QListWidgetItem(q.value(0).toString()+" | "+q.value(1).toString()+" "+q.value(4).toString()+"\n"+q.value(2).toString(),historico);
                item->setData(Qt::UserRole,q.value(3));
                item->setData(Qt::UserRole+1,q.value(2));
                item->setData(Qt::UserRole+2,q.value(1));
                item->setData(Qt::UserRole+3,q.value(4));
            }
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
        connect(historico,&QListWidget::currentRowChanged,pagina,[=](int indice){
            if (indice <= 0) {
                terminal->setDocument(aoVivo);
                return;
            }
            auto item = historico->item(indice);
            QFile log(item->data(Qt::UserRole).toString());
            anterior->clear();
            Terminal leitor;
            leitor.escrever(anterior,cabecalhoLog(item->data(Qt::UserRole+1).toString(),dir.path()));
            leitor.escrever(anterior,log.open(QIODevice::ReadOnly) ? QString::fromLocal8Bit(log.readAll()) : "Log indisponível.");
            Terminal().escrever(anterior,resultadoLog(item->data(Qt::UserRole+2).toString(),item->data(Qt::UserRole+3)));
            terminal->setDocument(anterior);
        });
        auto cores = std::make_shared<Terminal>();
        connect(motor,&Processo::saida,pagina,[=](QString texto){
            cores->escrever(aoVivo,texto);
            if (!historico->currentRow()) terminal->verticalScrollBar()->setValue(terminal->verticalScrollBar()->maximum());
        });
        connect(motor,&Processo::terminou,pagina,[=,this](int codigo,QString estado){
            *cores = Terminal();
            emit motor->saida(resultadoLog(estado,codigo));
            try {
                banco.consultar("UPDATE execucoes SET fim=datetime('now','localtime'),codigo=?,estado=? WHERE id=?",
                                {codigo,estado,motor->property("execucao")});
                atualizar();
                if (abas->currentWidget()==pagina)
                    statusBar()->showMessage(abas->tabText(abas->currentIndex())+" | "+dir.path()+" | "+estado+" | "+motor->property("comando").toString());
            } catch (const QString &erro) { QMessageBox::critical(this,"Histórico",erro); }
        });
        botao(linha,"Executar",[=,this] {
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
            auto opcao = opcoes->currentText();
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
                    if (!QRegularExpression("^[a-zA-Z0-9:._ -]+$").match(parametros).hasMatch())
                        throw QString("Informe as fases Maven.");
                    auto fases = parametros.toUpper().split(' ',Qt::SkipEmptyParts);
                    for (auto fase : fases)
                        if (!QStringList{"CLEAN","VALIDATE","COMPILE","TEST","PACKAGE","VERIFY","INSTALL","SITE","DEPLOY"}.contains(fase))
                            throw QString("Fase Maven inválida. ")+fase;
                    dados["mavenObjetivos"] = QJsonArray::fromStringList(fases);
                    comando = executavel+" "+parametros.toLower();
                    if (dados["mavenPularTestes"].toBool()) comando += " -DskipTests";
                } else comando = executavel+" spring-boot:run";
            } else if (opcoes->currentData().isValid()) {
                if (opcao=="Instalar serve global") {
                    if (QMessageBox::question(this,"Instalação global","Instalar serve globalmente?")!=QMessageBox::Yes) return;
                    comando = "npm install -g serve@latest";
                } else if (opcao=="Install") {
                    auto sockets = dados["installMaxsockets"].toString();
                    comando = "npm install";
                    if (!sockets.isEmpty()) comando += " --maxsockets "+QString::number(sockets.toInt());
                    comando += " "+dados["installOpts"].toString();
                } else if (opcao=="Build") {
                    comando = "npm run build "+dados["buildOpts"].toString();
                } else {
                    QDirIterator arquivos(dir.filePath("dist"),{"index.html"},QDir::Files,QDirIterator::Subdirectories);
                    QStringList pastas;
                    while (arquivos.hasNext()) pastas << dir.relativeFilePath(QFileInfo(arquivos.next()).absolutePath());
                    auto dist = escolher("Pasta dist",pastas);
                    if (dist.isEmpty()) return;
                    if (dist.contains('%')) throw QString("Pasta dist inválida.");
                    comando = "serve -s \""+dist+"\"";
                    auto porta = dados["servePort"].toString();
                    if (!porta.isEmpty()) comando += " -l "+QString::number(porta.toInt());
                    comando += " "+dados["serveOpts"].toString();
                }
                validarArgumentos(comando);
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
            QString sub = banco.logs+"/"+QString::number(id);
            if (!QDir().mkpath(sub)) throw QString("Erro ao criar pasta de logs.");
            auto caminho = sub+"/"+QUuid::createUuid().toString(QUuid::WithoutBraces)+".log";
            auto q = banco.consultar("INSERT INTO execucoes(projeto,comando,log) VALUES(?,?,?)",{id,comando,caminho});
            motor->setProperty("execucao",q.lastInsertId());
            motor->setProperty("comando",comando);
            historico->setCurrentRow(0);
            aoVivo->clear();
            *cores = Terminal();
            cores->escrever(aoVivo,cabecalhoLog(comando,dir.path()));
            const bool coresSpring = tipo=="JAVA" && (opcao=="spring-boot:run" || opcao=="Executar JAR");
            if (!motor->iniciar(dir.absolutePath(),comando,caminho,jdk,coresSpring)) {
                emit motor->terminou(-1,"ERRO");
                throw QString("Falha ao iniciar processo ou criar log.");
            }
            statusBar()->showMessage(abas->tabText(abas->currentIndex())+" | "+dir.path()+" | "+comando);
        });
        botao(linha,"Parar",[motor]{ motor->parar(); });
        botao(linha,"Limpar tela",[terminal]{ terminal->clear(); });
        int indice = abas->addTab(pagina,iconeProjeto(tipo),obj["nome"].toString());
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
        if (id && (!obj.contains("tipo") || motores.contains(id))) throw QString("Selecione um projeto com a aba fechada.");
        QDialog dialogo(this);
        dialogo.setWindowTitle(id ? obj["nome"].toString() : "Configurações gerais");
        dialogo.resize(540,300);
        auto form = new QFormLayout(&dialogo);
        QMap<QString,QLineEdit*> campos;
        QMap<QString,QCheckBox*> marcas;
        auto texto = [&](QString chave, QString titulo) {
            campos[chave] = new QLineEdit(obj[chave].toString());
            form->addRow(titulo,campos[chave]);
        };
        auto marca = [&](QString chave, QString titulo) {
            marcas[chave] = new QCheckBox(titulo);
            marcas[chave]->setChecked(obj[chave].toBool());
            form->addRow(marcas[chave]);
        };
        if (!id || obj["tipo"].toString()=="JAVA") {
            texto(id?"jdk":"jdkPadrao","Pasta do JDK");
            texto("pastaMaven","Pasta do Maven");
            texto("settingsXml","settings.xml");
            texto(id?"javaOpts":"javaOptsPadrao","Opções da JVM");
            if (id) marca("mavenPularTestes","Pular testes Maven");
            else marca("logsNaBarraStatus","Exibir logs na barra de status");
        } else if (obj["tipo"].toString()=="ANGULAR") {
            texto("installMaxsockets","Maxsockets (1 a 1000)");
            texto("installOpts","Opções de instalação");
            texto("buildOpts","Opções de build");
            texto("servePort","Porta do serve");
            texto("serveOpts","Opções do serve");
        } else texto("argumentosBat","Argumentos BAT");
        QDialogButtonBox botoes(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
        form->addRow(&botoes);
        connect(&botoes,&QDialogButtonBox::accepted,&dialogo,&QDialog::accept);
        connect(&botoes,&QDialogButtonBox::rejected,&dialogo,&QDialog::reject);
        if (!dialogo.exec()) return;
        for (auto it=campos.begin();it!=campos.end();++it) {
            auto valor = it.value()->text().trimmed();
            if (!valor.isEmpty() && (it.key()=="servePort" || it.key()=="installMaxsockets") &&
                (valor.toInt()<1 || valor.toInt()>(it.key()=="servePort"?65535:1000))) throw QString("Valor fora da faixa.");
            if (it.key().endsWith("Opts") || it.key()=="argumentosBat") validarArgumentos(valor);
            obj[it.key()] = valor;
        }
        for (auto it=marcas.begin();it!=marcas.end();++it) obj[it.key()] = it.value()->isChecked();
        if (id) banco.salvar(id,obj);
        else banco.configurar(obj);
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
        auto mensagem = restaurar ? "Substituir os cadastros e configurações e apagar histórico e logs locais?" :
                                    "Apagar o histórico e os logs locais?";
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
            if (i<0) { setWindowTitle("DevRunnerc"); statusBar()->clearMessage(); return; }
            auto id = abas->widget(i)->property("id").toInt();
            setWindowTitle("DevRunnerc — "+abas->tabText(i));
            auto motor = motores.value(id);
            auto texto = abas->tabText(i)+" | "+pasta(banco.dados(id));
            if (motor && motor->ativo()) texto += " | "+motor->property("comando").toString();
            statusBar()->showMessage(texto);
        });
        statusBar()->addPermanentWidget(new QLabel("DevRunnerc " DEVRUNNER_VERSAO));
        carregar();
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
