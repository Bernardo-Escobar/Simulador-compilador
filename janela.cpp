#include "janela.h"
#include "ui_janela.h"

#include <QDebug>
#include <QFont>
#include <QHeaderView>
#include <QAbstractItemView>

#include "Lexico.h"
#include "Sintatico.h"
#include "Semantico.h"

Janela::Janela(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::Janela)
{
    ui->setupUi(this);

    // Configurar tabela da UI
    ui->tabela->setColumnCount(6);

    ui->tabela->setHorizontalHeaderLabels({
        "Nome", "Tipo", "Modalidade", "Escopo", "Inicializado", "Usado"
    });

    ui->tabela->horizontalHeader()->setStretchLastSection(false);
    ui->tabela->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->tabela->verticalHeader()->setVisible(false);
    ui->tabela->setAlternatingRowColors(true);
    ui->tabela->setEditTriggers(QAbstractItemView::NoEditTriggers);

    // Console
    ui->saida->setFont(QFont("Consolas", 12));

    // Botão
    connect(ui->botaoCompilar, SIGNAL(clicked(bool)),
            this, SLOT(tratarCliqueBotao()));
}

Janela::~Janela()
{
    delete ui;
}

void Janela::tratarCliqueBotao()
{
    Lexico lex;
    Sintatico sint;

    sem.reset();

    lex.setInput(ui->entrada->toPlainText().toStdString().c_str());
    sem.setFonteOriginal(ui->entrada->toPlainText().toStdString());

    try {

        sint.parse(&lex, &sem);

        sem.verificarNaoUsadas();
        auto warnings = sem.getWarnings();

        QString saida;

        for (const auto& w : warnings)
        {
            saida += "\nWarning (" +
                     QString::number(w.getPosition()) +
                     "): " +
                     QString::fromStdString(w.getMessage());
        }
        saida += "\n\nCompilado com sucesso!";

        ui->saida->setText(saida);
        ui->ASM_text->setPlainText(QString::fromStdString(sem.getASM()));

        atualizarTabela();
    }
    catch (LexicalError err) {
        ui->saida->setText("Problema Lexico: " + QString(err.getMessage()));
    }
    catch (SyntacticError err) {
        ui->saida->setText("Problema Sintatico: " + QString(err.getMessage()));
    }
    catch (SemanticError err) {
        ui->saida->setText("Problema Semantico: " + QString(err.getMessage()));
    }
}

void Janela::atualizarTabela()
{
    auto lista = sem.getTabela();

    ui->tabela->setRowCount(0);

    for (const auto &s : lista) {
        int row = ui->tabela->rowCount();
        ui->tabela->insertRow(row);

        ui->tabela->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(s.nome)));
        ui->tabela->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(s.tipo)));
        ui->tabela->setItem(row, 2, new QTableWidgetItem(QString::fromStdString(s.modalidade)));
        ui->tabela->setItem(row, 3, new QTableWidgetItem(QString::number(s.escopo)));
        ui->tabela->setItem(row, 4, new QTableWidgetItem(s.inicializado ? "sim" : "nao"));
        ui->tabela->setItem(row, 5, new QTableWidgetItem(s.usado ? "sim" : "nao"));
    }
}