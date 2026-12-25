#pragma once
#include <QTextDocument>
#include <QTextCursor>
#include <QTextBlock>
#include <QStringList>

class Terminal {
    QTextCharFormat formato;
    QString pendente;
    QTextCursor cursor;
    int coluna = 0;
    int linhas = 1;
    int topo = 0;
    int linhaSalva = 0;
    int colunaSalva = 0;
    bool intenso = false;
    int frente = -1;

    static QColor cor(int indice) {
        static const char *paleta[] = {
            "#2e3436","#cc0000","#4e9a06","#c4a000","#3465a4","#75507b","#06989a","#d3d7cf",
            "#555753","#ef2929","#8ae234","#fce94f","#729fcf","#ad7fa8","#34e2e2","#eeeeec"
        };
        if (indice < 16) return QColor(paleta[indice]);
        if (indice >= 232) {
            int cinza = 8 + 10*(indice-232);
            return QColor(cinza,cinza,cinza);
        }
        static const int canal[] = {0,95,135,175,215,255};
        indice -= 16;
        return QColor(canal[indice/36],canal[indice/6%6],canal[indice%6]);
    }

    void ajustar(QString parametros) {
        const auto valores = parametros.split(';');
        for (int i=0;i<valores.size();++i) {
            bool valido = true;
            int n = valores[i].isEmpty() ? 0 : valores[i].toInt(&valido);
            if (!valores[i].isEmpty() && !valido) continue;
            if (n==0) {
                formato = QTextCharFormat();
                intenso = false;
                frente = -1;
            } else if (n==1 || n==22) {
                intenso = n==1;
                formato.setFontWeight(intenso ? QFont::Bold : QFont::Normal);
            } else if (n==3 || n==23) formato.setFontItalic(n==3);
            else if (n==4 || n==24) formato.setFontUnderline(n==4);
            else if (n==39) {
                frente = -1;
                formato.clearForeground();
            } else if (n==49) formato.clearBackground();
            else if (n>=30 && n<=37) frente = n-30;
            else if (n>=90 && n<=97) frente = n-90+8;
            else if (n>=40 && n<=47) formato.setBackground(cor(n-40));
            else if (n>=100 && n<=107) formato.setBackground(cor(n-100+8));
            else if (n==38 || n==48) {
                QColor personalizada;
                if (valores.value(i+1)=="5" && i+2<valores.size()) {
                    personalizada = cor(qBound(0,valores[i+2].toInt(),255));
                    i+=2;
                } else if (valores.value(i+1)=="2" && i+4<valores.size()) {
                    personalizada = QColor(valores[i+2].toInt(),valores[i+3].toInt(),valores[i+4].toInt());
                    i+=4;
                } else break;
                if (n==38) {
                    frente = -1;
                    formato.setForeground(personalizada);
                } else formato.setBackground(personalizada);
            }
            if (frente>=0) formato.setForeground(cor(intenso && frente<8 ? frente+8 : frente));
        }
    }

    void posicionar(QTextBlock linha, int destino) {
        coluna = qBound(0,destino,32767);
        cursor.setPosition(linha.position()+qMin(coluna,linha.length()-1));
    }

    void imprimir(QStringView trecho) {
        if (trecho.isEmpty()) return;
        int restante = cursor.block().length()-1;
        if (coluna>restante) cursor.insertText(QString(coluna-restante,' '),formato);
        if (coluna<restante)
            cursor.setPosition(cursor.position()+qMin(int(trecho.size()),restante-coluna),QTextCursor::KeepAnchor);
        cursor.insertText(trecho.toString(),formato);
        coluna = cursor.positionInBlock();
    }

    void moverParaLinha(int indice, int destino) {
        indice = qBound(topo,indice,topo+linhas-1);
        auto doc = cursor.document();
        if (indice>=doc->blockCount()) {
            cursor.movePosition(QTextCursor::End);
            int faltam = indice-doc->blockCount()+1;
            for (int i=0;i<faltam;++i) cursor.insertBlock();
        }
        posicionar(doc->findBlockByNumber(indice),destino);
    }

    void apagarTela(int modo) {
        auto doc = cursor.document();
        int linha = cursor.blockNumber();
        if (modo==3) {
            if (!topo) return;
            cursor.setPosition(0);
            cursor.setPosition(doc->findBlockByNumber(topo).position(),QTextCursor::KeepAnchor);
            cursor.removeSelectedText();
            linha -= topo;
            topo = 0;
        } else if (modo==1 || modo==2) {
            cursor.setPosition(doc->findBlockByNumber(topo).position());
            if (modo==2) cursor.movePosition(QTextCursor::End,QTextCursor::KeepAnchor);
            else cursor.setPosition(doc->findBlockByNumber(linha).position(),QTextCursor::KeepAnchor);
            cursor.removeSelectedText();
            for (int i=topo;i<linha;++i) cursor.insertBlock();
        } else if (modo==0) {
            cursor.movePosition(QTextCursor::End,QTextCursor::KeepAnchor);
            cursor.removeSelectedText();
        } else return;
        posicionar(doc->findBlockByNumber(linha),coluna);
        if (modo==1) controle('K',"1");
    }

    void controle(QChar codigo, const QString &parametros) {
        if (codigo=='m') {
            ajustar(parametros);
            return;
        }
        if (parametros.startsWith('?')) return;
        int valor = parametros.section(';',0,0).toInt();
        int passos = qBound(1,valor,32767);
        auto linha = cursor.block();
        if (codigo=='H' || codigo=='f' || codigo=='d') {
            int x = qBound(1,parametros.section(';',1,1).toInt(),32768)-1;
            moverParaLinha(topo+passos-1,codigo=='d' ? coluna : x);
        } else if (codigo=='s') {
            linhaSalva = linha.blockNumber()-topo;
            colunaSalva = coluna;
        } else if (codigo=='u') {
            moverParaLinha(topo+linhaSalva,colunaSalva);
        } else if (codigo=='A' || codigo=='B' || codigo=='E' || codigo=='F') {
            int sentido = (codigo=='A' || codigo=='F') ? -1 : 1;
            moverParaLinha(linha.blockNumber()+sentido*passos,codigo=='E' || codigo=='F' ? 0 : coluna);
        } else if (codigo=='C') posicionar(linha,coluna+passos);
        else if (codigo=='D') posicionar(linha,coluna-passos);
        else if (codigo=='G') posicionar(linha,passos-1);
        else if (codigo=='K') {
            if (valor==0 || valor==2) {
                if (valor==2) cursor.movePosition(QTextCursor::StartOfBlock);
                cursor.movePosition(QTextCursor::EndOfBlock,QTextCursor::KeepAnchor);
                cursor.removeSelectedText();
            } else if (valor==1) {
                int apagar = qMin(coluna+1,linha.length()-1);
                cursor.setPosition(linha.position());
                cursor.setPosition(linha.position()+apagar,QTextCursor::KeepAnchor);
                cursor.insertText(QString(apagar,' '),formato);
                posicionar(linha,coluna);
            }
        } else if (codigo=='J') apagarTela(valor);
    }

public:
    void escrever(QTextDocument *documento, QString texto, int altura = 24) {
        linhas = qMax(1,altura);
        topo = qBound(qMax(0,documento->blockCount()-linhas),topo,documento->blockCount()-1);
        texto.prepend(pendente);
        pendente.clear();
        if (cursor.isNull() || cursor.document()!=documento) {
            cursor = QTextCursor(documento);
            cursor.movePosition(QTextCursor::End);
            coluna = cursor.positionInBlock();
        }
        cursor.beginEditBlock();
        int inicio = 0;
        while (inicio<texto.size()) {
            int esc = inicio;
            while (esc<texto.size() && texto[esc].unicode()>=32) ++esc;
            imprimir(QStringView(texto).mid(inicio,esc-inicio));
            if (esc==texto.size()) break;
            auto caractere = texto[esc];
            inicio = esc+1;
            if (caractere=='\r') posicionar(cursor.block(),0);
            else if (caractere=='\b') posicionar(cursor.block(),coluna-1);
            else if (caractere=='\t') posicionar(cursor.block(),coluna+8-coluna%8);
            else if (caractere=='\n') {
                if (cursor.block().next().isValid()) posicionar(cursor.block().next(),0);
                else {
                    cursor.movePosition(QTextCursor::EndOfBlock);
                    cursor.insertBlock();
                    coluna = 0;
                    topo = qMax(topo,cursor.blockNumber()-linhas+1);
                }
            }
            if (caractere.unicode()!=27) continue;
            if (esc+1==texto.size()) {
                pendente = texto.mid(esc);
                break;
            }
            if (texto[inicio]==']') {
                // Título da janela e links OSC terminam com BEL ou ESC seguido de barra invertida.
                ++inicio;
                while (inicio<texto.size() && texto[inicio].unicode()!=7 &&
                       !(texto[inicio].unicode()==27 && inicio+1<texto.size() && texto[inicio+1]=='\\')) ++inicio;
                if (inicio==texto.size()) {
                    if (inicio-esc<4096) pendente = texto.mid(esc);
                    break;
                }
                inicio += texto[inicio].unicode()==7 ? 1 : 2;
                continue;
            }
            if (texto[inicio]!='[') {
                if (texto[inicio]=='7') controle('s',{});
                if (texto[inicio]=='8') controle('u',{});
                ++inicio;
                continue;
            }
            int fim = ++inicio;
            while (fim<texto.size() && texto[fim].unicode()>=32 && texto[fim].unicode()<64) ++fim;
            if (fim==texto.size()) {
                if (fim-esc<256) pendente = texto.mid(esc);
                break;
            }
            controle(texto[fim],texto.mid(inicio,fim-inicio));
            inicio = fim+1;
        }
        cursor.endEditBlock();
    }
};
