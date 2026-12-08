#ifndef JANELA_H
#define JANELA_H

#include <QMainWindow>
#include "Semantico.h"

namespace Ui {
class Janela;
}

class Janela : public QMainWindow
{
    Q_OBJECT

public:
    explicit Janela(QWidget *parent = nullptr);
    ~Janela();

private slots:
    void tratarCliqueBotao();
    void atualizarTabela();

private:
    Ui::Janela *ui;
    Semantico sem;
};

#endif // JANELA_H