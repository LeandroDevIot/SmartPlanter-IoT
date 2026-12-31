#ifndef PLANTAREPOSITORY_H
#define PLANTAREPOSITORY_H


#include <QSqlDatabase>
#include <QList>
#include <QPair>
#include <QString>

struct Planta
{
    int id;
    QString nome;
    QString nomeCientifico;
};


struct Cultivo
{
    int id;
    int faseAtualId;
    QString plantaNome;
    QString dataInicio;
    QString faseAtual;
    QString status;
};


struct HistoricoFase
{
    int id;
    int cultivoId;
    int faseId;
    QString nomeFase;
    QString dataInicio;
    QString dataFim;
    QString observacao;
};



struct ParametrosFase
{
    int faseId;

    double temperaturaMin;
    double temperaturaIdeal;
    double temperaturaMax;

    double umidadeArMin;
    double umidadeArIdeal;
    double umidadeArMax;

    double umidadeSoloMin;
    double umidadeSoloIdeal;
    double umidadeSoloMax;

    double luminosidadeMin;
    double luminosidadeIdeal;
    double luminosidadeMax;

    double fotoperiodoHoras;

    bool dadosValidos;
};



class PlantaRepository
{
public:
    explicit PlantaRepository(QSqlDatabase bancoDados);

    QList<Planta> listarTodas(bool &sucesso);

    bool obterCultivoAtivo(Cultivo &cultivo, bool &sucesso);

    QList<HistoricoFase> listarHistoricoFases(int cultivoId, bool &sucesso);

    bool obterParametrosFase(int faseId, ParametrosFase &parametros, bool &sucesso);

    bool iniciarCultivo(int plantaId, const QString &identificacaoVaso, const QString &dataInicio);

    bool inicializarTabelaHistoricoBomba();
    bool registrarEventoBomba(int cultivoId, qint64 timestampMs, bool ligada);
    QList<QPair<qint64, int>> carregarHistoricoBomba(qint64 desdeTimestampMs, bool &sucesso);

private:
    QSqlDatabase m_bancoDados;
};



#endif // PLANTAREPOSITORY_H
