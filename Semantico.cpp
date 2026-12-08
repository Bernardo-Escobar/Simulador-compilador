#include "Semantico.h"
#include "Constants.h"
#include "SemanticWarning.h"

#include <iostream>
#include <sstream>
#include <iomanip>
#include <cstdlib>

using namespace std;

static string inteiroParaASM(const string& lexema)
{
    try {
        if (lexema.rfind("0b", 0) == 0 || lexema.rfind("0B", 0) == 0)
            return to_string(stoll(lexema.substr(2), nullptr, 2));

        if (lexema.rfind("0x", 0) == 0 || lexema.rfind("0X", 0) == 0)
            return to_string(stoll(lexema.substr(2), nullptr, 16));
    } catch (...) {
        return lexema;
    }

    return lexema;
}

// =========================
// AUXILIARES DE TIPOS
// =========================
bool Semantico::ehNumerico(string tipo)
{
    return tipo == "int" || tipo == "float" || tipo == "double";
}

bool Semantico::ehInteiro(string tipo)
{
    return tipo == "int";
}

bool Semantico::tiposCompativeis(string destino, string origem)
{
    if (destino == origem)
        return true;

    if (ehNumerico(destino) && ehNumerico(origem))
        return true;

    return false;
}

void Semantico::validarAtribuicao(string destino, string origem, int pos)
{
    if (!tiposCompativeis(destino, origem)) {
        throw SemanticError(
            "Tipo incompatível: não é possível atribuir " + origem + " para " + destino,
            pos
            );
    }
}

// =========================
// AUXILIARES DE ROTINAS / T6
// =========================
string Semantico::rotuloRotinaASM(const string& nome) const
{
    return "ROT_" + nome;
}

AssinaturaRotina* Semantico::buscarRotina(const string& nome)
{
    for (auto &r : rotinas) {
        if (r.nome == nome)
            return &r;
    }

    return nullptr;
}

void Semantico::registrarInicioRotina(const string& nome, const string& tipoRetorno, const string& modalidade, int pos)
{
    AssinaturaRotina *existente = buscarRotina(nome);
    if (existente && existente->modalidade != modalidade)
        throw SemanticError("Rotina já declarada com outra modalidade: " + nome, pos);

    if (!existente) {
        AssinaturaRotina r;
        r.nome = nome;
        r.tipoRetorno = tipoRetorno;
        r.modalidade = modalidade;
        r.rotuloASM = rotuloRotinaASM(nome);
        rotinas.push_back(r);
        existente = &rotinas.back();
    } else {
        existente->tipoRetorno = tipoRetorno;
        existente->parametros.clear();
        existente->possuiReturn = false;
        existente->rotuloASM = rotuloRotinaASM(nome);
    }

    dentroSubrotinaASM = true;
    inicioSubrotinaASM = codigoASM.size();
    codigoASM += existente->rotuloASM + ":\n";
}

void Semantico::registrarParametroRotina(const string& nome, const string& tipo, const string& modalidade)
{
    if (subprogramaAtual.empty())
        return;

    AssinaturaRotina *r = buscarRotina(subprogramaAtual);
    if (!r)
        return;

    ParametroRotina p;
    p.nome = nome;
    Simbolo *simboloParametro = buscarSimbolo(nome);
    p.rotuloASM = simboloParametro ? simboloParametro->rotuloASM : nome;
    p.tipo = tipo;
    p.modalidade = modalidade;
    p.tamanho = simboloParametro ? simboloParametro->tamanho : 1;
    r->parametros.push_back(p);
}

void Semantico::atualizarUltimoParametroComoVetor()
{
    if (subprogramaAtual.empty())
        return;

    AssinaturaRotina *r = buscarRotina(subprogramaAtual);
    if (!r || r->parametros.empty())
        return;

    r->parametros.back().modalidade = "parametro_vetor";

    Simbolo *simb = buscarSimbolo(r->parametros.back().nome);
    if (simb)
        r->parametros.back().tamanho = simb->tamanho;
}

void Semantico::finalizarDeclaracaoRotina(bool exigeReturn, int pos)
{
    AssinaturaRotina *r = buscarRotina(subprogramaAtual);
    if (r && exigeReturn && !r->possuiReturn)
        throw SemanticError("A função \"" + subprogramaAtual + "\" precisa possuir retorno", pos);

    // Se for procedimento e o corpo não emitiu retorno explícito, encerramos com RETURN.
    if (r && r->modalidade == "procedimento")
        codigoASM += "RETURN\n";

    // Remove o código da rotina do fluxo principal e guarda para ser emitido
    // no fim do .text. Isso evita que o BIP execute a rotina antes do programa principal.
    if (dentroSubrotinaASM && inicioSubrotinaASM <= codigoASM.size()) {
        string trechoRotina = codigoASM.substr(inicioSubrotinaASM);
        codigoASM.erase(inicioSubrotinaASM);
        codigoSubrotinasASM += trechoRotina;
    }

    dentroSubrotinaASM = false;
    inicioSubrotinaASM = 0;
}

void Semantico::iniciarChamadaRotina(const string& nome, bool emExpressao, int pos)
{
    AssinaturaRotina *r = buscarRotina(nome);
    if (!r)
        throw SemanticError("A rotina \"" + nome + "\" não existe", pos);

    if (emExpressao && r->modalidade != "funcao")
        throw SemanticError("A rotina \"" + nome + "\" não retorna valor e não pode ser usada em expressão", pos);

    if (!emExpressao && r->modalidade != "funcao" && r->modalidade != "procedimento")
        throw SemanticError("Identificador não é função/procedimento: " + nome, pos);

    ChamadaRotina c;
    c.nome = nome;
    c.emExpressao = emExpressao;
    c.pos = pos;
    pilhaChamadasRotina.push_back(c);
}

void Semantico::registrarArgumentoChamada(int pos)
{
    if (pilhaChamadasRotina.empty())
        return;

    ChamadaRotina &c = pilhaChamadasRotina.back();

    if (pilhaTipos.empty())
        throw SemanticError("Argumento inválido na chamada da rotina \"" + c.nome + "\"", pos);

    string tipoArg = pilhaTipos.top();
    pilhaTipos.pop();

    string modalidadeArg = "valor";
    if (!pilhaModalidadesExpr.empty()) {
        modalidadeArg = pilhaModalidadesExpr.back();
        pilhaModalidadesExpr.pop_back();
    }

    string opArg = "";
    if (!pilhaOperandosASM.empty()) {
        opArg = pilhaOperandosASM.back();
        pilhaOperandosASM.pop_back();
    }

    int tamanhoArg = 1;
    if (modalidadeArg == "vetor" || modalidadeArg == "parametro_vetor") {
        Simbolo *argVet = buscarSimbolo(opArg);
        if (argVet)
            tamanhoArg = argVet->tamanho > 0 ? argVet->tamanho : 1;
    }

    // Se o argumento foi calculado e está no ACC, salvamos em temporário agora.
    // Assim argumentos seguintes não sobrescrevem o valor antes do CALL.
    if (opArg == "__ACC__") {
        opArg = novoTemporarioASM();
        codigoASM += "STO " + opArg + "\n";
    }

    c.tiposArgumentos.push_back(tipoArg);
    c.modalidadesArgumentos.push_back(modalidadeArg);
    c.tamanhosArgumentos.push_back(tamanhoArg);
    c.operandosArgumentosASM.push_back(opArg);
}

void Semantico::finalizarChamadaRotina(int pos)
{
    if (pilhaChamadasRotina.empty())
        return;

    ChamadaRotina c = pilhaChamadasRotina.back();
    pilhaChamadasRotina.pop_back();

    AssinaturaRotina *r = buscarRotina(c.nome);
    if (!r)
        throw SemanticError("A rotina \"" + c.nome + "\" não existe", pos);

    if (c.tiposArgumentos.size() != r->parametros.size()) {
        string tipoRotina = (r->modalidade == "funcao") ? "função" : "procedimento";
        throw SemanticError(
            "A " + tipoRotina + " \"" + c.nome + "\" esperava " +
            to_string(r->parametros.size()) + " parâmetro(s), mas foram passado(s) " +
            to_string(c.tiposArgumentos.size()) + " parâmetro(s)",
            pos
            );
    }

    for (size_t i = 0; i < r->parametros.size(); i++) {
        ParametroRotina &p = r->parametros[i];
        string tipoArg = c.tiposArgumentos[i];
        string modalidadeArg = (i < c.modalidadesArgumentos.size()) ? c.modalidadesArgumentos[i] : "valor";

        if (!tiposCompativeis(p.tipo, tipoArg)) {
            throw SemanticError(
                "Parâmetro " + to_string(i + 1) + " da rotina \"" + c.nome +
                "\" esperava " + p.tipo + ", mas recebeu " + tipoArg,
                pos
                );
        }

        bool parametroEhVetor = (p.modalidade == "parametro_vetor");
        bool argumentoEhVetor = (modalidadeArg == "vetor" || modalidadeArg == "parametro_vetor");

        if (parametroEhVetor && !argumentoEhVetor) {
            throw SemanticError(
                "Parâmetro " + to_string(i + 1) + " da rotina \"" + c.nome +
                "\" esperava vetor, mas recebeu valor simples",
                pos
                );
        }

        if (!parametroEhVetor && argumentoEhVetor) {
            throw SemanticError(
                "Parâmetro " + to_string(i + 1) + " da rotina \"" + c.nome +
                "\" esperava valor simples, mas recebeu vetor",
                pos
                );
        }

        if (parametroEhVetor) {
            int tamArg = (i < c.tamanhosArgumentos.size()) ? c.tamanhosArgumentos[i] : 1;
            p.tamanho = tamArg > 0 ? tamArg : 1;

            Simbolo *simboloParametro = nullptr;
            for (auto &simb : tabela) {
                if (simb.rotuloASM == p.rotuloASM) {
                    simboloParametro = &simb;
                    break;
                }
            }
            if (simboloParametro)
                simboloParametro->tamanho = p.tamanho;
        }
    }

    // Passagem por cópia.
    // Valor simples: copia o valor para a área do parâmetro.
    // Vetor: copia cada posição do vetor de origem para o vetor parâmetro.
    for (size_t i = 0; i < r->parametros.size(); i++) {
        string opArg = c.operandosArgumentosASM[i];
        if (opArg.empty())
            continue;

        ParametroRotina &p = r->parametros[i];
        bool parametroEhVetor = (p.modalidade == "parametro_vetor");

        if (!parametroEhVetor) {
            carregarOperandoASM(opArg);
            codigoASM += "STO " + p.rotuloASM + "\n";
            liberarTemporarioASM(opArg);
            continue;
        }

        Simbolo *argVet = buscarSimbolo(opArg);
        if (!argVet)
            throw SemanticError("Argumento vetorial inválido na chamada da rotina \"" + c.nome + "\"", pos);

        int tam = p.tamanho > 0 ? p.tamanho : 1;
        for (int idx = 0; idx < tam; idx++) {
            string temp = novoTemporarioASM();
            codigoASM += "LDI " + to_string(idx) + "\n";
            codigoASM += "STO $indr\n";
            codigoASM += "LDV " + argVet->rotuloASM + "\n";
            codigoASM += "STO " + temp + "\n";
            codigoASM += "LDI " + to_string(idx) + "\n";
            codigoASM += "STO $indr\n";
            codigoASM += "LD " + temp + "\n";
            codigoASM += "STOV " + p.rotuloASM + "\n";
            liberarTemporarioASM(temp);
        }
    }

    codigoASM += "CALL " + r->rotuloASM + "\n";

    Simbolo *s = buscarSimbolo(c.nome);
    if (s)
        s->usado = true;

    if (c.emExpressao)
        pilhaOperandosASM.push_back("__ACC__");
}

// =========================
// GERAÇÃO ASM
// =========================
void Semantico::carregarOperandoASM(const string& op)
{
    if (op == "__ACC__")
        return;

    if (op.rfind("#", 0) == 0)
        codigoASM += "LDI " + op.substr(1) + "\n";
    else
        codigoASM += "LD " + op + "\n";
}

string Semantico::novoTemporarioASM()
{
    if (!temporariosLivresASM.empty())
    {
        string temp = temporariosLivresASM.back();
        temporariosLivresASM.pop_back();
        return temp;
    }

    if (proximoTempASM > 1023)
        throw SemanticError("Sem temporários ASM disponíveis", 0);

    return to_string(proximoTempASM++);
}

bool Semantico::ehTemporarioASM(const string& op)
{
    if (op.empty())
        return false;

    for (char c : op)
    {
        if (c < '0' || c > '9')
            return false;
    }

    int endereco = stoi(op);
    return endereco >= 1000 && endereco <= 1023;
}

void Semantico::liberarTemporarioASM(const string& op)
{
    if (!ehTemporarioASM(op))
        return;

    if (find(temporariosLivresASM.begin(), temporariosLivresASM.end(), op) == temporariosLivresASM.end())
        temporariosLivresASM.push_back(op);
}

void Semantico::materializarACCSeNecessario()
{
    for (string &op : pilhaOperandosASM)
    {
        if (op == "__ACC__")
        {
            string temp = novoTemporarioASM();
            codigoASM += "STO " + temp + "\n";
            op = temp;
            return;
        }
    }
}

void Semantico::gerarOperacaoASM(const string& operador)
{
    if (pilhaOperandosASM.size() < 2)
        return;

    string op2 = pilhaOperandosASM.back();
    pilhaOperandosASM.pop_back();

    string op1 = pilhaOperandosASM.back();
    pilhaOperandosASM.pop_back();

    // Caso comum em vetor: o segundo operando já está no ACC.
    // Ex.: vet[0] + vet[1] gera primeiro STO 1001, depois LDV vet e ADD 1001.
    if (op2 == "__ACC__" && op1 != "__ACC__")
    {
        bool imediatoOp1 = op1.rfind("#", 0) == 0;
        string valorOp1 = imediatoOp1 ? op1.substr(1) : op1;

        if (operador == "+")
            codigoASM += string(imediatoOp1 ? "ADDI " : "ADD ") + valorOp1 + "\n";
        else if (operador == "&")
            codigoASM += string(imediatoOp1 ? "ANDI " : "AND ") + valorOp1 + "\n";
        else if (operador == "|")
            codigoASM += string(imediatoOp1 ? "ORI " : "OR ") + valorOp1 + "\n";
        else if (operador == "^")
            codigoASM += string(imediatoOp1 ? "XORI " : "XOR ") + valorOp1 + "\n";
        else
        {
            string temp = novoTemporarioASM();
            codigoASM += "STO " + temp + "\n";
            carregarOperandoASM(op1);

            if (operador == "-")
                codigoASM += "SUB " + temp + "\n";
            else if (operador == "<<")
                codigoASM += "SLL " + temp + "\n";
            else if (operador == ">>")
                codigoASM += "SRL " + temp + "\n";
            else {
                liberarTemporarioASM(temp);
                return;
            }

            op2 = temp;
        }

        liberarTemporarioASM(op1);
        liberarTemporarioASM(op2);
        pilhaOperandosASM.push_back("__ACC__");
        return;
    }

    carregarOperandoASM(op1);

    bool imediato = op2.rfind("#", 0) == 0;
    string valor = imediato ? op2.substr(1) : op2;

    if (operador == "+")
        codigoASM += string(imediato ? "ADDI " : "ADD ") + valor + "\n";
    else if (operador == "-")
        codigoASM += string(imediato ? "SUBI " : "SUB ") + valor + "\n";
    else if (operador == "&")
        codigoASM += string(imediato ? "ANDI " : "AND ") + valor + "\n";
    else if (operador == "|")
        codigoASM += string(imediato ? "ORI " : "OR ") + valor + "\n";
    else if (operador == "^")
        codigoASM += string(imediato ? "XORI " : "XOR ") + valor + "\n";
    else if (operador == "<<")
        codigoASM += "SLL " + valor + "\n";
    else if (operador == ">>")
        codigoASM += "SRL " + valor + "\n";
    else
        return;

    liberarTemporarioASM(op1);
    liberarTemporarioASM(op2);
    pilhaOperandosASM.push_back("__ACC__");
}


void Semantico::gerarOperacaoRelacionalASM(const string& operador)
{
    if (pilhaOperandosASM.size() < 2)
        return;

    string op2 = pilhaOperandosASM.back();
    pilhaOperandosASM.pop_back();

    string op1 = pilhaOperandosASM.back();
    pilhaOperandosASM.pop_back();

    // Se o segundo operando está no acumulador, precisamos salvá-lo antes
    // de carregar o primeiro operando para fazer a subtração/comparação.
    if (op2 == "__ACC__")
    {
        op2 = novoTemporarioASM();
        codigoASM += "STO " + op2 + "\n";
    }

    carregarOperandoASM(op1);

    bool imediato = op2.rfind("#", 0) == 0;
    string valor = imediato ? op2.substr(1) : op2;

    codigoASM += string(imediato ? "SUBI " : "SUB ") + valor + "\n";

    string rotuloVerdadeiro = "REL_VERDADEIRO" + to_string(contadorRelacionalASM);
    string rotuloFim = "FIM_REL" + to_string(contadorRelacionalASM);
    contadorRelacionalASM++;

    if (operador == ">")
        codigoASM += "BGT " + rotuloVerdadeiro + "\n";
    else if (operador == "<")
        codigoASM += "BLT " + rotuloVerdadeiro + "\n";
    else if (operador == ">=")
        codigoASM += "BGE " + rotuloVerdadeiro + "\n";
    else if (operador == "<=")
        codigoASM += "BLE " + rotuloVerdadeiro + "\n";
    else if (operador == "==")
        codigoASM += "BEQ " + rotuloVerdadeiro + "\n";
    else if (operador == "!=")
        codigoASM += "BNE " + rotuloVerdadeiro + "\n";
    else
        return;

    codigoASM += "LDI 0\n";
    codigoASM += "JMP " + rotuloFim + "\n";
    codigoASM += rotuloVerdadeiro + ":\n";
    codigoASM += "LDI 1\n";
    codigoASM += rotuloFim + ":\n";

    liberarTemporarioASM(op1);
    liberarTemporarioASM(op2);

    // Resultado booleano da relação: 0 = falso, 1 = verdadeiro.
    pilhaOperandosASM.push_back("__ACC__");
}

void Semantico::finalizarAtribuicaoASM(const string& destino)
{
    if (!pilhaOperandosASM.empty())
    {
        string op = pilhaOperandosASM.back();
        pilhaOperandosASM.pop_back();

        if (op != "__ACC__")
            carregarOperandoASM(op);

        liberarTemporarioASM(op);
    }

    codigoASM += "STO " + destino + "\n";
    pilhaOperandosASM.clear();
}

void Semantico::finalizarAtribuicaoVetorASM(const string& vetor, const string& indice)
{
    if (pilhaOperandosASM.empty())
        return;

    string valor = pilhaOperandosASM.back();
    pilhaOperandosASM.pop_back();

    // Se o valor da direita está no acumulador, ele precisa ser salvo antes
    // de carregar o índice do vetor, pois carregar o índice sobrescreve o ACC.
    if (valor == "__ACC__")
    {
        valor = novoTemporarioASM();
        codigoASM += "STO " + valor + "\n";
    }

    carregarOperandoASM(indice);
    codigoASM += "STO $indr\n";

    carregarOperandoASM(valor);
    codigoASM += "STOV " + vetor + "\n";

    liberarTemporarioASM(indice);
    liberarTemporarioASM(valor);

    pilhaOperandosASM.clear();
}


void Semantico::finalizarEntradaPendenteASM(int pos)
{
    if (entradaPendenteNome.empty())
        return;

    Simbolo *s = buscarSimbolo(entradaPendenteNome);
    if (!s)
        throw SemanticError("Identificador não declarado: " + entradaPendenteNome, pos);

    if (s->modalidade == "vetor" || s->modalidade == "parametro_vetor")
        throw SemanticError("Entrada em vetor exige índice: " + entradaPendenteNome, pos);

    s->inicializado = true;
    s->usado = true;

    codigoASM += "LD $in_port\n";
    codigoASM += "STO " + s->rotuloASM + "\n";

    entradaPendenteNome = "";
}

void Semantico::gerarSaidaASM()
{
    if (!pilhaOperandosASM.empty())
    {
        string op = pilhaOperandosASM.back();
        pilhaOperandosASM.pop_back();

        if (op != "__ACC__")
            carregarOperandoASM(op);

        liberarTemporarioASM(op);
    }

    codigoASM += "STO $out_port\n";
    pilhaOperandosASM.clear();
}

void Semantico::finalizarAtribuicaoAtual(int pos)
{
    Simbolo *s = buscarSimbolo(ultimoId);

    if (!s)
        throw SemanticError("Identificador não declarado: " + ultimoId, pos);

    if (!pilhaTipos.empty())
    {
        string tipoExpr = pilhaTipos.top();
        pilhaTipos.pop();
        if (!pilhaModalidadesExpr.empty())
            pilhaModalidadesExpr.pop_back();
        validarAtribuicao(s->tipo, tipoExpr, pos);
    }

    s->inicializado = true;
    s->usado = true;

    if (destinoAtualEhVetor)
        finalizarAtribuicaoVetorASM(s->rotuloASM, indiceDestinoVetorASM);
    else
        finalizarAtribuicaoASM(s->rotuloASM);

    ultimoId = "";
    destinoAtualEhVetor = false;
    indiceDestinoVetorASM = "";
}

// =========================
// VERIFICAÇÕES SEMÂNTICAS
// =========================
void Semantico::aplicarOperacao(string op, int pos)
{
    if (pilhaTipos.size() < 2)
        return;

    string t2 = pilhaTipos.top();
    pilhaTipos.pop();

    string t1 = pilhaTipos.top();
    pilhaTipos.pop();

    if (!pilhaModalidadesExpr.empty())
        pilhaModalidadesExpr.pop_back();
    if (!pilhaModalidadesExpr.empty())
        pilhaModalidadesExpr.pop_back();

    if (op == "||" || op == "&&") {
        if (t1 != "bool" || t2 != "bool") {
            throw SemanticError("Operação lógica inválida entre " + t1 + " e " + t2, pos);
        }

        pilhaTipos.push("bool");
        pilhaModalidadesExpr.push_back("valor");
        return;
    }

    if (op == "|" || op == "^" || op == "&" || op == "shift") {
        if (!ehInteiro(t1) || !ehInteiro(t2)) {
            throw SemanticError("Operação bitwise inválida entre " + t1 + " e " + t2, pos);
        }

        pilhaTipos.push("int");
        pilhaModalidadesExpr.push_back("valor");
        return;
    }

    if (op == "rel") {
        if (!tiposCompativeis(t1, t2) && !tiposCompativeis(t2, t1)) {
            throw SemanticError("Comparação inválida entre " + t1 + " e " + t2, pos);
        }

        pilhaTipos.push("bool");
        pilhaModalidadesExpr.push_back("valor");
        return;
    }

    if (op == "arit_baixa" || op == "arit_alta") {
        if (!ehNumerico(t1) || !ehNumerico(t2)) {
            throw SemanticError("Operação aritmética inválida entre " + t1 + " e " + t2, pos);
        }

        if (t1 == "double" || t2 == "double")
            pilhaTipos.push("double");
        else if (t1 == "float" || t2 == "float")
            pilhaTipos.push("float");
        else
            pilhaTipos.push("int");

        pilhaModalidadesExpr.push_back("valor");
        return;
    }
}

void Semantico::aplicarOperacaoUnaria(int pos)
{
    if (pilhaTipos.empty())
        return;

    string t = pilhaTipos.top();
    pilhaTipos.pop();

    if (!pilhaModalidadesExpr.empty())
        pilhaModalidadesExpr.pop_back();

    if (operadorUnarioAtual == "!") {
        if (t != "bool")
            throw SemanticError("Operação ! exige bool, mas recebeu " + t, pos);
        pilhaTipos.push("bool");
        pilhaModalidadesExpr.push_back("valor");
        return;
    }

    if (operadorUnarioAtual == "~") {
        if (t != "int")
            throw SemanticError("Operação ~ exige int, mas recebeu " + t, pos);
        pilhaTipos.push("int");
        pilhaModalidadesExpr.push_back("valor");
        return;
    }

    if (!ehNumerico(t))
        throw SemanticError("Operação unária inválida para o tipo " + t, pos);

    pilhaTipos.push(t);
    pilhaModalidadesExpr.push_back("valor");
}

void Semantico::validarCondicaoBool(const string& contexto, int pos)
{
    if (pilhaTipos.empty())
        return;

    string t = pilhaTipos.top();
    pilhaTipos.pop();
    if (!pilhaModalidadesExpr.empty())
        pilhaModalidadesExpr.pop_back();

    if (t != "bool")
        throw SemanticError("Expressão do " + contexto + " deve ser bool", pos);
}


void Semantico::iniciarIfASM(int pos)
{
    validarCondicaoBool("if", pos);

    string rotuloFalso = "SENAO" + to_string(contadorIfASM);
    string rotuloFim = "FIMSE" + to_string(contadorIfASM);
    contadorIfASM++;

    if (!pilhaOperandosASM.empty())
    {
        string cond = pilhaOperandosASM.back();
        pilhaOperandosASM.pop_back();

        if (cond != "__ACC__")
            carregarOperandoASM(cond);

        liberarTemporarioASM(cond);
    }

    // A condição booleana deve estar no ACC.
    // 0 = falso, qualquer valor diferente de 0 = verdadeiro.
    codigoASM += "SUBI 0\n";
    codigoASM += "BEQ " + rotuloFalso + "\n";

    pilhaIfFalsoASM.push_back(rotuloFalso);
    pilhaIfFimASM.push_back(rotuloFim);
    pilhaIfFimEmitidoASM.push_back(false);
}

void Semantico::finalizarThenIfASM()
{
    if (pilhaIfFalsoASM.empty() || pilhaIfFimASM.empty())
        return;

    string rotuloFalso = pilhaIfFalsoASM.back();
    string rotuloFim = pilhaIfFimASM.back();

    codigoASM += "JMP " + rotuloFim + "\n";
    codigoASM += rotuloFalso + ":\n";
    codigoASM += rotuloFim + ":\n";

    if (!pilhaIfFimEmitidoASM.empty())
        pilhaIfFimEmitidoASM.back() = true;
}

void Semantico::iniciarElseASM()
{
    if (pilhaIfFalsoASM.empty() || pilhaIfFimASM.empty())
        return;

    string rotuloFim = pilhaIfFimASM.back();
    string sufixoFim = rotuloFim + ":\n";

    // No #42 emitimos também o FIMSE para suportar if simples.
    // Se existir else, removemos esse FIMSE provisório para que o fluxo falso
    // caia diretamente no bloco else. O JMP do fim do then pula para o FIMSE
    // definitivo, emitido no #44.
    if (!pilhaIfFimEmitidoASM.empty() && pilhaIfFimEmitidoASM.back())
    {
        if (codigoASM.size() >= sufixoFim.size() &&
            codigoASM.compare(codigoASM.size() - sufixoFim.size(), sufixoFim.size(), sufixoFim) == 0)
        {
            codigoASM.erase(codigoASM.size() - sufixoFim.size());
            pilhaIfFimEmitidoASM.back() = false;
        }
    }
}

void Semantico::finalizarElseASM()
{
    if (pilhaIfFimASM.empty())
        return;

    string rotuloFim = pilhaIfFimASM.back();
    codigoASM += rotuloFim + ":\n";

    pilhaIfFimASM.pop_back();

    if (!pilhaIfFalsoASM.empty())
        pilhaIfFalsoASM.pop_back();

    if (!pilhaIfFimEmitidoASM.empty())
        pilhaIfFimEmitidoASM.pop_back();
}


void Semantico::iniciarWhileASM()
{
    string rotuloInicio = "WHILE" + to_string(contadorWhileASM);
    string rotuloFim = "FIMWHILE" + to_string(contadorWhileASM);
    contadorWhileASM++;

    codigoASM += rotuloInicio + ":\n";

    pilhaWhileInicioASM.push_back(rotuloInicio);
    pilhaWhileFimASM.push_back(rotuloFim);
}

void Semantico::validarCondicaoWhileASM(int pos)
{
    validarCondicaoBool("while", pos);

    if (pilhaWhileFimASM.empty())
        return;

    string rotuloFim = pilhaWhileFimASM.back();

    if (!pilhaOperandosASM.empty())
    {
        string cond = pilhaOperandosASM.back();
        pilhaOperandosASM.pop_back();

        if (cond != "__ACC__")
            carregarOperandoASM(cond);

        liberarTemporarioASM(cond);
    }

    // 0 = falso. Se a condição for falsa, sai do while.
    codigoASM += "SUBI 0\n";
    codigoASM += "BEQ " + rotuloFim + "\n";
}

void Semantico::finalizarWhileASM()
{
    if (pilhaWhileInicioASM.empty() || pilhaWhileFimASM.empty())
        return;

    string rotuloInicio = pilhaWhileInicioASM.back();
    string rotuloFim = pilhaWhileFimASM.back();

    codigoASM += "JMP " + rotuloInicio + "\n";
    codigoASM += rotuloFim + ":\n";

    pilhaWhileInicioASM.pop_back();
    pilhaWhileFimASM.pop_back();
}

void Semantico::iniciarDoWhileASM()
{
    string rotuloInicio = "DOWHILE" + to_string(contadorDoWhileASM);
    contadorDoWhileASM++;

    codigoASM += rotuloInicio + ":\n";
    pilhaDoWhileInicioASM.push_back(rotuloInicio);
}

void Semantico::finalizarCondicaoDoWhileASM(int pos)
{
    validarCondicaoBool("do while", pos);
}

void Semantico::finalizarDoWhileASM()
{
    if (pilhaDoWhileInicioASM.empty())
        return;

    string rotuloInicio = pilhaDoWhileInicioASM.back();

    if (!pilhaOperandosASM.empty())
    {
        string cond = pilhaOperandosASM.back();
        pilhaOperandosASM.pop_back();

        if (cond != "__ACC__")
            carregarOperandoASM(cond);

        liberarTemporarioASM(cond);
    }

    // 0 = falso. Se for verdadeiro, volta para o início do do while.
    codigoASM += "SUBI 0\n";
    codigoASM += "BNE " + rotuloInicio + "\n";

    pilhaDoWhileInicioASM.pop_back();
}


void Semantico::iniciarForASM()
{
    string rotuloInicio = "PARA" + to_string(contadorForASM);
    string rotuloFim = "FIMPARA" + to_string(contadorForASM);
    contadorForASM++;

    pilhaForInicioASM.push_back(rotuloInicio);
    pilhaForFimASM.push_back(rotuloFim);
}

void Semantico::marcarInicioForASM()
{
    if (pilhaForInicioASM.empty())
        return;

    codigoASM += pilhaForInicioASM.back() + ":\n";
}

void Semantico::validarCondicaoForASM(int pos)
{
    validarCondicaoBool("for", pos);

    if (pilhaForFimASM.empty())
        return;

    string rotuloFim = pilhaForFimASM.back();

    if (!pilhaOperandosASM.empty())
    {
        string cond = pilhaOperandosASM.back();
        pilhaOperandosASM.pop_back();

        if (cond != "__ACC__")
            carregarOperandoASM(cond);

        liberarTemporarioASM(cond);
    }

    // 0 = falso. Se a condição for falsa, sai do for.
    codigoASM += "SUBI 0\n";
    codigoASM += "BEQ " + rotuloFim + "\n";
}

void Semantico::iniciarCapturaUpdateForASM()
{
    // O update do for é analisado antes do corpo, mas deve executar depois dele.
    // Por isso marcamos a posição atual e, no #73, retiramos esse trecho do ASM
    // principal para guardá-lo e emitir somente no fim do laço.
    pilhaForUpdateInicioASM.push_back(codigoASM.size());
}

void Semantico::iniciarCorpoForASM()
{
    string codigoUpdate = "";

    if (!pilhaForUpdateInicioASM.empty())
    {
        size_t inicioUpdate = pilhaForUpdateInicioASM.back();
        pilhaForUpdateInicioASM.pop_back();

        if (inicioUpdate <= codigoASM.size())
        {
            codigoUpdate = codigoASM.substr(inicioUpdate);
            codigoASM.erase(inicioUpdate);
        }
    }

    pilhaForUpdateASM.push_back(codigoUpdate);
}

void Semantico::finalizarForASM()
{
    if (pilhaForInicioASM.empty() || pilhaForFimASM.empty())
        return;

    string rotuloInicio = pilhaForInicioASM.back();
    string rotuloFim = pilhaForFimASM.back();
    string codigoUpdate = "";

    if (!pilhaForUpdateASM.empty())
    {
        codigoUpdate = pilhaForUpdateASM.back();
        pilhaForUpdateASM.pop_back();
    }

    codigoASM += codigoUpdate;
    codigoASM += "JMP " + rotuloInicio + "\n";
    codigoASM += rotuloFim + ":\n";

    pilhaForInicioASM.pop_back();
    pilhaForFimASM.pop_back();
}



// =========================
// AÇÕES SEMÂNTICAS
// =========================
void Semantico::executeAction(int action, const Token *token)
{
    cout << "AÇÃO = " << action
         << " | TOKEN = " << token->getId()
         << " | LEXEMA = " << token->getLexeme()
         << endl;

    switch (action)
    {
    case 1: tipoAtual = "int"; break;
    case 2: tipoAtual = "float"; break;
    case 3: tipoAtual = "bool"; break;
    case 4: tipoAtual = "char"; break;
    case 5: tipoAtual = "double"; break;
    case 6: tipoAtual = "string"; break;
    case 7: tipoAtual = "void"; break;

    // decl_ou_func ::= tipo ID #10 ...
    case 10:
        inserirSimbolo(token->getLexeme(), tipoAtual, "variavel", false, token->getPosition());
        ultimoId = token->getLexeme();
        break;

    case 11:
        ultimoId = "";
        break;

    case 12:
    {
        Simbolo *s = buscarSimbolo(ultimoId);
        if (s && !pilhaTipos.empty()) {
            string tipoExpr = pilhaTipos.top();
            pilhaTipos.pop();
            if (!pilhaModalidadesExpr.empty())
                pilhaModalidadesExpr.pop_back();
            validarAtribuicao(s->tipo, tipoExpr, token->getPosition());
            s->inicializado = true;
            finalizarAtribuicaoASM(s->rotuloASM);
        }
        break;
    }

    case 13:
    {
        Simbolo *s = buscarSimbolo(ultimoId);
        if (s) {
            s->modalidade = "vetor";
            try {
                s->tamanho = stoi(token->getLexeme());
            } catch (...) {
                s->tamanho = 1;
            }
        }
        break;
    }

    case 14:
    {
        Simbolo *s = buscarSimbolo(ultimoId);
        if (s && !pilhaTipos.empty()) {
            string tipoExpr = pilhaTipos.top();
            pilhaTipos.pop();
            if (!pilhaModalidadesExpr.empty())
                pilhaModalidadesExpr.pop_back();
            validarAtribuicao(s->tipo, tipoExpr, token->getPosition());
            s->inicializado = true;
            finalizarAtribuicaoASM(s->rotuloASM);
        }
        break;
    }

    // função tipada: o ID já entrou como variavel no #10; aqui convertemos para funcao
    case 60:
    {
        Simbolo *s = buscarSimbolo(ultimoId);
        if (s) {
            s->modalidade = "funcao";
            s->inicializado = true;
        }
        subprogramaAtual = ultimoId;
        registrarInicioRotina(subprogramaAtual, s ? s->tipo : tipoAtual, "funcao", token->getPosition());
        escopoAtual++; // escopo dos parametros e corpo
        break;
    }

    case 61:
        break;

    case 62:
    {
        Simbolo *f = buscarSimbolo(subprogramaAtual);
        if (f && !pilhaTipos.empty()) {
            string tipoRetorno = pilhaTipos.top();
            pilhaTipos.pop();
            if (!pilhaModalidadesExpr.empty())
                pilhaModalidadesExpr.pop_back();
            validarAtribuicao(f->tipo, tipoRetorno, token->getPosition());
        }

        AssinaturaRotina *r = buscarRotina(subprogramaAtual);
        if (r)
            r->possuiReturn = true;

        // O retorno da função fica no ACC, permitindo uso em expressões/atribuições.
        if (!pilhaOperandosASM.empty()) {
            string opRet = pilhaOperandosASM.back();
            pilhaOperandosASM.pop_back();
            if (opRet != "__ACC__")
                carregarOperandoASM(opRet);
            liberarTemporarioASM(opRet);
        }
        codigoASM += "RETURN\n";
        pilhaOperandosASM.clear();
        break;
    }

    case 63:
        finalizarDeclaracaoRotina(true, token->getPosition());
        if (escopoAtual > 0) escopoAtual--;
        subprogramaAtual = "";
        ultimoId = "";
        break;

    // comando iniciado por ID
    case 20:
        ultimoId = token->getLexeme();
        break;

    case 21:
        finalizarAtribuicaoAtual(token->getPosition());
        break;

    case 22:
    {
        Simbolo *s = buscarSimbolo(ultimoId);
        if (!s)
            throw SemanticError("Vetor não declarado: " + ultimoId, token->getPosition());
        if (s->modalidade != "vetor" && s->modalidade != "parametro_vetor")
            throw SemanticError("Identificador não é vetor: " + ultimoId, token->getPosition());

        if (!pilhaTipos.empty()) {
            string indice = pilhaTipos.top();
            pilhaTipos.pop();
            if (indice != "int")
                throw SemanticError("Índice de vetor deve ser inteiro", token->getPosition());
            if (!pilhaModalidadesExpr.empty())
                pilhaModalidadesExpr.pop_back();
        }

        if (!pilhaOperandosASM.empty()) {
            indiceDestinoVetorASM = pilhaOperandosASM.back();
            pilhaOperandosASM.pop_back();
        }

        // Quando o índice do destino é uma expressão, por exemplo vet[x + 2],
        // o resultado fica no ACC. O lado direito da atribuição será gerado
        // depois e pode sobrescrever o ACC. Por isso materializamos o índice
        // em um temporário antes de continuar.
        if (indiceDestinoVetorASM == "__ACC__") {
            indiceDestinoVetorASM = novoTemporarioASM();
            codigoASM += "STO " + indiceDestinoVetorASM + "\n";
        }

        destinoAtualEhVetor = true;
        break;
    }

    // cout / cin
    case 30:
    case 31:
    case 32:
        break;

    case 33:
        finalizarEntradaPendenteASM(token->getPosition());
        break;

    case 34:
        if (!pilhaTipos.empty())
            pilhaTipos.pop();
        if (!pilhaModalidadesExpr.empty())
            pilhaModalidadesExpr.pop_back();
        gerarSaidaASM();
        break;

    case 35:
    {
        // O #35 acontece logo após o ID do cin. Neste ponto ainda não sabemos
        // se será uma variável simples (cin >> x) ou um vetor (cin >> vet[i]).
        // Por isso, finalizamos a entrada anterior, caso exista, e deixamos
        // este ID pendente até o #36 ou até o fim do cin (#33).
        finalizarEntradaPendenteASM(token->getPosition());

        Simbolo *s = buscarSimbolo(token->getLexeme());
        if (!s)
            throw SemanticError("Identificador não declarado: " + token->getLexeme(), token->getPosition());

        entradaPendenteNome = s->nome;
        break;
    }

    case 36:
    {
        if (entradaPendenteNome.empty())
            throw SemanticError("Entrada em vetor inválida", token->getPosition());

        Simbolo *s = buscarSimbolo(entradaPendenteNome);
        if (!s)
            throw SemanticError("Vetor não declarado: " + entradaPendenteNome, token->getPosition());

        if (s->modalidade != "vetor" && s->modalidade != "parametro_vetor")
            throw SemanticError("Identificador não é vetor: " + entradaPendenteNome, token->getPosition());

        if (!pilhaTipos.empty()) {
            string t = pilhaTipos.top();
            pilhaTipos.pop();
            if (t != "int")
                throw SemanticError("Índice de vetor deve ser inteiro", token->getPosition());
            if (!pilhaModalidadesExpr.empty())
                pilhaModalidadesExpr.pop_back(); // modalidade do índice
        }

        string indiceASM = "";
        if (!pilhaOperandosASM.empty()) {
            indiceASM = pilhaOperandosASM.back();
            pilhaOperandosASM.pop_back();
        }

        if (indiceASM == "__ACC__") {
            indiceASM = novoTemporarioASM();
            codigoASM += "STO " + indiceASM + "\n";
        }

        carregarOperandoASM(indiceASM);
        codigoASM += "STO $indr\n";
        codigoASM += "LD $in_port\n";
        codigoASM += "STOV " + s->rotuloASM + "\n";

        liberarTemporarioASM(indiceASM);

        s->inicializado = true;
        s->usado = true;
        entradaPendenteNome = "";
        break;
    }

    // if/else
    case 40:
        iniciarIfASM(token->getPosition());
        break;

    case 41:
        escopoAtual++;
        break;

    case 42:
        if (escopoAtual > 0) escopoAtual--;
        finalizarThenIfASM();
        break;

    case 43:
        iniciarElseASM();
        escopoAtual++;
        break;

    case 44:
        if (escopoAtual > 0) escopoAtual--;
        finalizarElseASM();
        break;

    // while
    case 50:
        iniciarWhileASM();
        break;

    case 51:
        validarCondicaoWhileASM(token->getPosition());
        break;

    case 52:
        escopoAtual++;
        break;

    case 53:
        if (escopoAtual > 0) escopoAtual--;
        finalizarWhileASM();
        break;

    // for
    case 70:
        iniciarForASM();
        break;

    case 71:
        marcarInicioForASM();
        break;

    case 72:
        iniciarCapturaUpdateForASM();
        break;

    case 73:
        iniciarCorpoForASM();
        escopoAtual++;
        break;

    case 74:
        if (escopoAtual > 0) escopoAtual--;
        finalizarForASM();
        break;

    case 75:
        validarCondicaoForASM(token->getPosition());
        break;

    case 76:
        ultimoId = token->getLexeme();
        break;

    case 77:
        finalizarAtribuicaoAtual(token->getPosition());
        break;

    // do-while
    case 80:
        iniciarDoWhileASM();
        escopoAtual++;
        break;

    case 81:
        if (escopoAtual > 0) escopoAtual--;
        break;

    case 82:
        finalizarCondicaoDoWhileASM(token->getPosition());
        break;

    case 83:
        finalizarDoWhileASM();
        break;

    // procedimento
    case 100:
        inserirSimbolo(token->getLexeme(), "void", "procedimento", true, token->getPosition());
        subprogramaAtual = token->getLexeme();
        ultimoId = token->getLexeme();
        registrarInicioRotina(subprogramaAtual, "void", "procedimento", token->getPosition());
        break;

    case 101:
        escopoAtual++; // parametros e corpo do procedimento
        break;

    case 102:
        break;

    case 103:
        finalizarDeclaracaoRotina(false, token->getPosition());
        if (escopoAtual > 0) escopoAtual--;
        subprogramaAtual = "";
        ultimoId = "";
        break;

    // parâmetros
    case 110:
        inserirSimbolo(token->getLexeme(), tipoAtual, "parametro", true, token->getPosition());
        registrarParametroRotina(token->getLexeme(), tipoAtual, "parametro");
        ultimoId = token->getLexeme();
        break;

    case 111:
    {
        Simbolo *s = buscarSimbolo(ultimoId);
        if (s)
            s->modalidade = "parametro_vetor";
        atualizarUltimoParametroComoVetor();
        break;
    }

    // chamada de função/procedimento em comando: ID #20 '(' #90 args ')' #91 ';'
    case 90:
    {
        Simbolo *s = buscarSimbolo(ultimoId);
        if (!s)
            throw SemanticError("Função/procedimento não declarado: " + ultimoId, token->getPosition());
        if (s->modalidade != "funcao" && s->modalidade != "procedimento")
            throw SemanticError("Identificador não é função/procedimento: " + ultimoId, token->getPosition());
        s->usado = true;
        iniciarChamadaRotina(ultimoId, false, token->getPosition());
        break;
    }

    case 91:
        finalizarChamadaRotina(token->getPosition());
        ultimoId = "";
        break;

    case 120:
        registrarArgumentoChamada(token->getPosition());
        break;

    // expressões
    case 200:
        aplicarOperacao("||", token->getPosition());
        break;

    case 201:
        aplicarOperacao("&&", token->getPosition());
        break;

    case 202:
        aplicarOperacao("|", token->getPosition());
        gerarOperacaoASM("|");
        break;

    case 203:
        aplicarOperacao("^", token->getPosition());
        gerarOperacaoASM("^");
        break;

    case 204:
        aplicarOperacao("&", token->getPosition());
        gerarOperacaoASM("&");
        break;

    case 205:
        aplicarOperacao("rel", token->getPosition());
        gerarOperacaoRelacionalASM(operadorRelacionalAtual);
        break;

    case 206:
        aplicarOperacao("shift", token->getPosition());
        gerarOperacaoASM(operadorShiftAtual);
        break;

    case 207:
        aplicarOperacao("arit_baixa", token->getPosition());
        gerarOperacaoASM(operadorAritBaixaAtual);
        break;

    case 208:
        aplicarOperacao("arit_alta", token->getPosition());
        // O requisito do T4 cobra soma/subtração e bit a bit. MUL/DIV/MOD ficam apenas validados semanticamente.
        pilhaOperandosASM.clear();
        break;

    case 209:
        aplicarOperacaoUnaria(token->getPosition());
        break;

    // literais
    case 220:
    case 221:
    case 222:
        pilhaTipos.push("int");
        pilhaModalidadesExpr.push_back("valor");
        pilhaOperandosASM.push_back("#" + inteiroParaASM(token->getLexeme()));
        break;

    case 223:
        pilhaTipos.push("float");
        pilhaModalidadesExpr.push_back("valor");
        break;

    case 224:
        pilhaTipos.push("string");
        pilhaModalidadesExpr.push_back("valor");
        break;

    case 225:
        pilhaTipos.push("char");
        pilhaModalidadesExpr.push_back("valor");
        break;

    case 226:
    {
        Simbolo *s = buscarSimbolo(token->getLexeme());
        if (!s)
            throw SemanticError("Identificador não declarado: " + token->getLexeme(), token->getPosition());

        s->usado = true;

        if (!s->inicializado)
            addWarning("Identificador usado sem inicialização: " + token->getLexeme(), token->getPosition());

        pilhaTipos.push(s->tipo);
        pilhaModalidadesExpr.push_back(s->modalidade);

        if (s->modalidade == "variavel" || s->modalidade == "vetor" ||
            s->modalidade == "parametro" || s->modalidade == "parametro_vetor")
        {
            if (s->modalidade == "vetor" || s->modalidade == "parametro_vetor")
                pilhaOperandosASM.push_back(s->nome); // acesso vetorial precisa do nome original até o #227
            else
                pilhaOperandosASM.push_back(s->rotuloASM);
        }

        idExpressaoAtual = token->getLexeme();
        break;
    }

    case 227:
    {
        if (!pilhaTipos.empty()) {
            string indice = pilhaTipos.top();
            pilhaTipos.pop();
            if (indice != "int")
                throw SemanticError("Índice de vetor deve ser inteiro", token->getPosition());
            if (!pilhaModalidadesExpr.empty())
                pilhaModalidadesExpr.pop_back(); // modalidade do índice
        }

        string indiceASM = "";
        if (!pilhaOperandosASM.empty()) {
            indiceASM = pilhaOperandosASM.back();
            pilhaOperandosASM.pop_back();
        }

        // O nome do vetor não pode vir de idExpressaoAtual, pois o ID usado
        // dentro do índice também executa #226 e sobrescreve essa variável.
        // Ex.: vet[x] => #226(vet), #226(x), #227. Aqui idExpressaoAtual seria "x".
        // Portanto, depois de remover o índice da pilha ASM, o próximo item
        // abaixo dele é o nome real do vetor.
        if (pilhaOperandosASM.empty())
            throw SemanticError("Acesso inválido a vetor", token->getPosition());

        string vetorASM = pilhaOperandosASM.back();
        pilhaOperandosASM.pop_back();

        Simbolo *s = buscarSimbolo(vetorASM);
        if (!s)
            throw SemanticError("Vetor não declarado: " + vetorASM, token->getPosition());
        if (s->modalidade != "vetor" && s->modalidade != "parametro_vetor")
            throw SemanticError("Identificador não é vetor: " + vetorASM, token->getPosition());

        if (!pilhaModalidadesExpr.empty())
            pilhaModalidadesExpr.pop_back(); // modalidade do vetor base

        // Se já existe resultado anterior no ACC, salve antes de calcular o índice,
        // pois LDI/LD do índice sobrescreve o acumulador.
        materializarACCSeNecessario();

        carregarOperandoASM(indiceASM);
        codigoASM += "STO $indr\n";
        liberarTemporarioASM(indiceASM);
        codigoASM += "LDV " + s->rotuloASM + "\n";
        pilhaOperandosASM.push_back("__ACC__");
        pilhaModalidadesExpr.push_back("valor");
        break;
    }

    case 228:
    {
        // Se já existe um resultado de função/operação no ACC, ele precisa ser
        // salvo antes desta nova chamada. O CALL da nova função sobrescreve o ACC.
        // Ex.: final = soma(total, c) + mistura(a, b, c);
        // Sem isso, o retorno de soma(total, c) seria perdido antes do ADD.
        materializarACCSeNecessario();

        Simbolo *s = buscarSimbolo(idExpressaoAtual);
        if (!s)
            throw SemanticError("Função não declarada: " + idExpressaoAtual, token->getPosition());
        if (s->modalidade != "funcao")
            throw SemanticError("Identificador não é função: " + idExpressaoAtual, token->getPosition());
        s->usado = true;
        iniciarChamadaRotina(idExpressaoAtual, true, token->getPosition());
        break;
    }

    case 229:
        // O tipo da função já foi empilhado no #226.
        // Aqui validamos parâmetros, geramos cópias e emitimos CALL.
        finalizarChamadaRotina(token->getPosition());
        if (!pilhaModalidadesExpr.empty())
            pilhaModalidadesExpr.back() = "valor";
        break;

    // operadores capturados antes da redução da expressão
    case 300: operadorRelacionalAtual = ">";  break;
    case 301: operadorRelacionalAtual = "<";  break;
    case 302: operadorRelacionalAtual = ">="; break;
    case 303: operadorRelacionalAtual = "<="; break;
    case 304: operadorRelacionalAtual = "=="; break;
    case 305: operadorRelacionalAtual = "!="; break;

    case 310: operadorShiftAtual = "<<"; break;
    case 311: operadorShiftAtual = ">>"; break;

    case 320: operadorAritBaixaAtual = "+"; break;
    case 321: operadorAritBaixaAtual = "-"; break;

    case 330: operadorAritAltaAtual = "*"; break;
    case 331: operadorAritAltaAtual = "/"; break;
    case 332: operadorAritAltaAtual = "%"; break;

    case 340: operadorUnarioAtual = "-"; break;
    case 341: operadorUnarioAtual = "!"; break;
    case 342: operadorUnarioAtual = "~"; break;

    default:
        break;
    }
}

void Semantico::inserirSimbolo(string nome, string tipo, string modalidade, bool inicializado, int pos)
{
    if (existeNoEscopoAtual(nome))
        throw SemanticError("Identificador já declarado no escopo atual: " + nome, pos);

    Simbolo s;
    s.nome = nome;
    if (escopoAtual > 0 && !subprogramaAtual.empty())
        s.rotuloASM = subprogramaAtual + "_" + nome;
    else if (escopoAtual > 0)
        s.rotuloASM = "esc" + to_string(escopoAtual) + "_" + nome;
    else
        s.rotuloASM = nome;
    s.tipo = tipo;
    s.modalidade = modalidade;
    s.escopo = escopoAtual;
    s.inicializado = inicializado;
    s.usado = false;
    s.pos = pos;

    tabela.push_back(s);
}

bool Semantico::existeNoEscopoAtual(string nome)
{
    for (auto &s : tabela) {
        if (s.nome != nome || s.escopo != escopoAtual)
            continue;

        // Dentro de sub-rotinas o escopo numérico é reutilizado entre funções.
        // O rótulo ASM diferencia a rotina dona daquele identificador.
        if (escopoAtual > 0 && !subprogramaAtual.empty()) {
            string prefixo = subprogramaAtual + "_";
            if (s.rotuloASM.rfind(prefixo, 0) == 0)
                return true;
        }
        // Fora de sub-rotina, quando estamos em blocos globais (if/while/for),
        // não podemos considerar símbolos locais de funções anteriores.
        // Ex.: parâmetro calcula_vet tem escopo 1 e nome "vet", mas não pertence
        // ao bloco global; ele só deve ser visível dentro de ROT_calcula.
        else if (escopoAtual > 0) {
            string prefixoBloco = "esc" + to_string(escopoAtual) + "_";
            if (s.rotuloASM.rfind(prefixoBloco, 0) == 0)
                return true;
        }
        else {
            return true;
        }
    }

    return false;
}

Simbolo* Semantico::buscarSimbolo(string nome)
{
    // Busca local dentro da sub-rotina atual sem vazar símbolos de outra rotina
    // que tenha usado o mesmo número de escopo.
    if (escopoAtual > 0 && !subprogramaAtual.empty()) {
        string prefixo = subprogramaAtual + "_";

        for (int e = escopoAtual; e >= 1; e--) {
            for (auto it = tabela.rbegin(); it != tabela.rend(); ++it) {
                if (it->nome == nome && it->escopo == e && it->rotuloASM.rfind(prefixo, 0) == 0)
                    return &(*it);
            }
        }

        // Depois dos locais/parâmetros, procura globais: variáveis, vetores e rotinas.
        for (auto it = tabela.rbegin(); it != tabela.rend(); ++it) {
            if (it->nome == nome && it->escopo == 0)
                return &(*it);
        }

        return nullptr;
    }

    for (int e = escopoAtual; e >= 0; e--) {
        for (auto it = tabela.rbegin(); it != tabela.rend(); ++it) {
            if (it->nome != nome || it->escopo != e)
                continue;

            // Fora de sub-rotina, escopos > 0 representam blocos do programa
            // principal. Ignore símbolos de funções/procedimentos que usam o
            // mesmo número de escopo, como calcula_vet, soma_a, etc.
            if (e > 0) {
                string prefixoBloco = "esc" + to_string(e) + "_";
                if (it->rotuloASM.rfind(prefixoBloco, 0) != 0)
                    continue;
            }

            return &(*it);
        }
    }

    return nullptr;
}

const vector<Simbolo>& Semantico::getTabela() const
{
    return tabela;
}

void Semantico::verificarNaoUsadas()
{
    for (auto &s : tabela)
    {
        if ((s.modalidade == "variavel" || s.modalidade == "vetor" ||
             s.modalidade == "funcao" || s.modalidade == "parametro" ||
             s.modalidade == "parametro_vetor") &&
            s.inicializado && !s.usado)
        {
            addWarning("Identificador inicializado sem usar: " + s.nome, s.pos);
        }
    }
}

void Semantico::addWarning(const string& msg, int pos)
{
    warnings.push_back(SemanticWarning(msg, pos));
}

const vector<SemanticWarning>& Semantico::getWarnings() const
{
    return warnings;
}

void Semantico::reset()
{
    tabela.clear();
    warnings.clear();
    pilhaOperandosASM.clear();
    pilhaModalidadesExpr.clear();
    temporariosLivresASM.clear();

    while (!pilhaTipos.empty())
        pilhaTipos.pop();

    escopoAtual = 0;
    tipoAtual = "";
    ultimoId = "";
    idExpressaoAtual = "";
    subprogramaAtual = "";
    operadorPendenteASM = "";
    posBuscaASM = 0;
    ignorarProximoInteiroASM = false;
    destinoAtualEhVetor = false;
    indiceDestinoVetorASM = "";
    entradaPendenteNome = "";
    proximoTempASM = 1000;
    contadorRelacionalASM = 1;
    contadorIfASM = 1;
    contadorWhileASM = 1;
    contadorDoWhileASM = 1;
    contadorForASM = 1;
    pilhaIfFalsoASM.clear();
    pilhaIfFimASM.clear();
    pilhaIfFimEmitidoASM.clear();
    pilhaWhileInicioASM.clear();
    pilhaWhileFimASM.clear();
    pilhaDoWhileInicioASM.clear();
    pilhaForInicioASM.clear();
    pilhaForFimASM.clear();
    pilhaForUpdateASM.clear();
    pilhaForUpdateInicioASM.clear();

    operadorRelacionalAtual = "";
    operadorShiftAtual = "";
    operadorAritBaixaAtual = "";
    operadorAritAltaAtual = "";
    operadorUnarioAtual = "";

    codigoASM = "";
    codigoSubrotinasASM = "";
    dentroSubrotinaASM = false;
    inicioSubrotinaASM = 0;
    rotinas.clear();
    pilhaChamadasRotina.clear();
}

string Semantico::getASM() const
{
    string asmFinal = ".data\n";

    for (const auto &s : tabela) {
        if (s.modalidade == "variavel" || s.modalidade == "parametro")
            asmFinal += s.rotuloASM + ": 0\n";
        else if (s.modalidade == "vetor" || s.modalidade == "parametro_vetor") {
            asmFinal += s.rotuloASM + ": ";
            int tam = s.tamanho > 0 ? s.tamanho : 1;
            for (int i = 0; i < tam; i++) {
                if (i > 0) asmFinal += ",";
                asmFinal += "0";
            }
            asmFinal += "\n";
        }
    }

    asmFinal += ".text\n";
    asmFinal += codigoASM;

    // Quando existem sub-rotinas, NÃO usamos mais JMP FIM_PROGRAMA.
    // O Bipide estava acusando erro de rótulo nesse salto.
    // A forma mais segura é encerrar o programa principal com HLT 0
    // antes de listar as rotinas no final do arquivo. Assim o fluxo
    // principal não cai dentro das sub-rotinas após terminar.
    if (!codigoSubrotinasASM.empty()) {
        if (!asmFinal.empty() && asmFinal.back() != '\n')
            asmFinal += "\n";

        asmFinal += "HLT 0\n";
        asmFinal += "\n";
        asmFinal += codigoSubrotinasASM;
    }

    return asmFinal;
}

void Semantico::setFonteOriginal(const string& fonte)
{
    fonteOriginal = fonte;
}
