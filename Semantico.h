#ifndef SEMANTICO_H
#define SEMANTICO_H

#include "Token.h"
#include "SemanticError.h"
#include "SemanticWarning.h"

#include <string>
#include <vector>
#include <stack>
#include <algorithm>

using namespace std;

struct Simbolo {
    string nome;
    string rotuloASM;
    string tipo;
    string modalidade; // variavel, vetor, funcao, procedimento, parametro, parametro_vetor
    int escopo;
    bool inicializado;
    bool usado;
    int pos;
    int tamanho = 1;
};

struct ParametroRotina {
    string nome;
    string rotuloASM;
    string tipo;
    string modalidade; // parametro ou parametro_vetor
    int tamanho = 1;
};

struct AssinaturaRotina {
    string nome;
    string tipoRetorno;   // void para procedimentos
    string modalidade;    // funcao ou procedimento
    string rotuloASM;
    vector<ParametroRotina> parametros;
    bool possuiReturn = false;
};

struct ChamadaRotina {
    string nome;
    bool emExpressao = false;
    int pos = 0;
    vector<string> tiposArgumentos;
    vector<string> modalidadesArgumentos;
    vector<int> tamanhosArgumentos;
    vector<string> operandosArgumentosASM;
};

class Semantico
{
private:
    vector<Simbolo> tabela;
    vector<SemanticWarning> warnings;

    string tipoAtual;
    string ultimoId;
    string idExpressaoAtual;
    string subprogramaAtual;
    string codigoASM; // codigo principal; getASM() monta .data + .text
    string codigoSubrotinasASM; // codigo das funcoes/procedimentos movido para o fim
    size_t inicioSubrotinaASM = 0;
    bool dentroSubrotinaASM = false;
    vector<AssinaturaRotina> rotinas;
    vector<ChamadaRotina> pilhaChamadasRotina;
    string operadorPendenteASM;
    string fonteOriginal;
    size_t posBuscaASM;
    bool ignorarProximoInteiroASM = false;
    bool destinoAtualEhVetor = false;
    string indiceDestinoVetorASM;
    string entradaPendenteNome;
    int proximoTempASM = 1000;
    vector<string> temporariosLivresASM;
    int contadorRelacionalASM = 1;
    int contadorIfASM = 1;
    int contadorWhileASM = 1;
    int contadorDoWhileASM = 1;
    int contadorForASM = 1;
    vector<string> pilhaIfFalsoASM;
    vector<string> pilhaIfFimASM;
    vector<bool> pilhaIfFimEmitidoASM;
    vector<string> pilhaWhileInicioASM;
    vector<string> pilhaWhileFimASM;
    vector<string> pilhaDoWhileInicioASM;
    vector<string> pilhaForInicioASM;
    vector<string> pilhaForFimASM;
    vector<string> pilhaForUpdateASM;
    vector<size_t> pilhaForUpdateInicioASM;
    int escopoAtual = 0;

    stack<string> pilhaTipos;
    vector<string> pilhaOperandosASM;
    vector<string> pilhaModalidadesExpr;

    string operadorRelacionalAtual;
    string operadorShiftAtual;
    string operadorAritBaixaAtual;
    string operadorAritAltaAtual;
    string operadorUnarioAtual;

    string rotuloRotinaASM(const string& nome) const;
    AssinaturaRotina* buscarRotina(const string& nome);
    void registrarInicioRotina(const string& nome, const string& tipoRetorno, const string& modalidade, int pos);
    void registrarParametroRotina(const string& nome, const string& tipo, const string& modalidade);
    void atualizarUltimoParametroComoVetor();
    void finalizarDeclaracaoRotina(bool exigeReturn, int pos);
    void iniciarChamadaRotina(const string& nome, bool emExpressao, int pos);
    void registrarArgumentoChamada(int pos);
    void finalizarChamadaRotina(int pos);

    void carregarOperandoASM(const string& op);
    void gerarOperacaoASM(const string& operador);
    void gerarOperacaoRelacionalASM(const string& operador);
    void finalizarAtribuicaoASM(const string& destino);
    void finalizarAtribuicaoVetorASM(const string& vetor, const string& indice);
    void gerarSaidaASM();
    string novoTemporarioASM();
    bool ehTemporarioASM(const string& op);
    void liberarTemporarioASM(const string& op);
    void materializarACCSeNecessario();
    void finalizarEntradaPendenteASM(int pos);

    bool ehNumerico(string tipo);
    bool ehInteiro(string tipo);
    bool tiposCompativeis(string destino, string origem);
    void validarAtribuicao(string destino, string origem, int pos);
    void aplicarOperacao(string op, int pos);
    void aplicarOperacaoUnaria(int pos);
    void validarCondicaoBool(const string& contexto, int pos);
    void iniciarIfASM(int pos);
    void finalizarThenIfASM();
    void iniciarElseASM();
    void finalizarElseASM();
    void iniciarWhileASM();
    void validarCondicaoWhileASM(int pos);
    void finalizarWhileASM();
    void iniciarDoWhileASM();
    void finalizarCondicaoDoWhileASM(int pos);
    void finalizarDoWhileASM();
    void iniciarForASM();
    void marcarInicioForASM();
    void validarCondicaoForASM(int pos);
    void iniciarCapturaUpdateForASM();
    void iniciarCorpoForASM();
    void finalizarForASM();
    void finalizarAtribuicaoAtual(int pos);

public:
    void executeAction(int action, const Token *token);

    void inserirSimbolo(string nome, string tipo, string modalidade, bool inicializado, int pos);
    Simbolo* buscarSimbolo(string nome);
    bool existeNoEscopoAtual(string nome);

    void addWarning(const string& msg, int pos);
    const vector<SemanticWarning>& getWarnings() const;

    void verificarNaoUsadas();
    void reset();
    void setFonteOriginal(const string& fonte);

    const vector<Simbolo>& getTabela() const;
    string getASM() const;
};

#endif
