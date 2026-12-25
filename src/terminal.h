#pragma once
#include <QTextDocument>
#include <QTextCursor>
#include <QStringList>

class Terminal {
    QTextCharFormat formato;
    QString pendente;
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
            bool valido;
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

public:
    void escrever(QTextDocument *documento, QString texto) {
        texto.prepend(pendente);
        pendente.clear();
        QTextCursor cursor(documento);
        cursor.movePosition(QTextCursor::End);
        cursor.beginEditBlock();
        int inicio = 0;
        while (inicio<texto.size()) {
            int esc = texto.indexOf(QChar(27),inicio);
            if (esc<0) {
                cursor.insertText(texto.mid(inicio),formato);
                break;
            }
            cursor.insertText(texto.mid(inicio,esc-inicio),formato);
            if (esc+1==texto.size()) {
                pendente = texto.mid(esc);
                break;
            }
            inicio = esc+1;
            if (texto[inicio]!='[') continue;
            int fim = ++inicio;
            while (fim<texto.size() && texto[fim].unicode()>=32 && texto[fim].unicode()<64) ++fim;
            if (fim==texto.size()) {
                if (fim-esc<256) pendente = texto.mid(esc);
                break;
            }
            if (texto[fim]=='m') ajustar(texto.mid(inicio,fim-inicio));
            inicio = fim+1;
        }
        cursor.endEditBlock();
    }
};
