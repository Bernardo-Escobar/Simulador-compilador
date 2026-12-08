# 🛠️ Compilador Didático em C++ com Qt

Projeto acadêmico desenvolvido para a avaliação M3. O compilador analisa uma linguagem didática com sintaxe semelhante à de C e exibe, em uma interface Qt, os diagnósticos da compilação, a tabela de símbolos e o código Assembly para o processador didático BIP.

---

## 🎯 Objetivo

Implementar as etapas de análise léxica, sintática e semântica de um compilador e gerar código Assembly para as construções implementadas. A interface permite digitar um programa e inspecionar o resultado de cada compilação.

## 🧱 Estrutura de Arquivos

Estrutura sugerida para a raiz do repositório:

```text
├── Teste.pro                # Projeto Qt configurado com qmake
├── main.cpp                 # Inicialização da aplicação
├── janela.cpp / janela.h    # Interface e integração com o compilador
├── janela.ui                # Definição visual da janela
├── Lexico.cpp / Lexico.h    # Análise léxica
├── Sintatico.cpp / Sintatico.h # Análise sintática SLR
├── Semantico.cpp / Semantico.h # Análise semântica e geração de Assembly
├── Constants.cpp / Constants.h # Constantes e tabelas dos analisadores
├── Token.h                  # Representação dos tokens
├── *Error.h                 # Cabeçalhos de erros de análise
├── SemanticWarning.h        # Representação de avisos semânticos
├── Novo.gals                # Especificação léxica e gramatical do GALS
└── README.md
```

No ZIP original, `Teste.pro` e os arquivos C++ estão em `M3_2_Final_V7/M2_1_Final/M2_1/`. O arquivo `Novo.gals` está na raiz do ZIP e serve para consultar ou editar a definição da linguagem. Os analisadores já acompanham o projeto.

## ⚙️ Como Compilar e Executar

Use **Qt Creator**, **Qt 6 com Qt Widgets** e um kit C++ de desktop com **qmake**. O pacote contém artefatos gerados com o kit **Qt 6.11.0 MinGW 64-bit**, que pode ser usado como referência no Windows.

1. Abra o Qt Creator e selecione **Open Project**.
2. Abra o arquivo `Teste.pro`.
3. Selecione um kit de desktop compatível e clique em **Configure Project**.
4. Clique em **Run** para compilar e abrir a interface.

## ✅ Funcionalidades

- **Análise léxica.** Reconhece identificadores, palavras reservadas, literais, operadores e comentários.
- **Análise sintática.** Valida construções da linguagem, incluindo declarações, atribuições, expressões, condicionais, laços e rotinas.
- **Análise semântica.** Verifica declarações, escopos, compatibilidade de tipos e argumentos de chamadas, além de emitir avisos sobre símbolos não utilizados.
- **Tabela de símbolos.** Exibe nome, tipo, modalidade, escopo e indicadores de inicialização e uso.
- **Geração de código.** Exibe o Assembly gerado com as seções `.data` e `.text`. A saída `cout` do exemplo é traduzida em uma instrução de saída do BIP.

## 🧪 Exemplo de Execução

Cole o programa na área de entrada e clique em **Compilar**:

```cpp
int a = 2;
int b = 3;
int soma;

soma = a + b;
cout << soma;
```

A interface exibe a confirmação da compilação, a tabela de símbolos com `a`, `b` e `soma`, e o Assembly da soma e da saída.

## 📚 Conceitos Praticados

- Tokens, gramáticas e análise sintática SLR.
- Ações semânticas, escopos e tabela de símbolos.
- Verificação de tipos e geração de código Assembly.
- Integração dos analisadores com uma interface Qt Widgets.

## 👨‍💻 Autores

- Bernardo Escobar
- Gabriel Santos
- Jallison

## 📝 Licença

Projeto acadêmico. O pacote original não inclui um arquivo de licença.
