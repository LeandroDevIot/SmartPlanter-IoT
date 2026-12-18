#ifndef PLANTAREPOSITORY_H
#define PLANTAREPOSITORY_H


#include <QSqlDatabase>
#include <QList>
#include <QString>

struct Planta
{
    int id;
    QString nome;
    QString nomeCientifico;
};

class PlantaRepository
{
public:
    explicit PlantaRepository(QSqlDatabase bancoDados);

    QList<Planta> listarTodas(bool &sucesso);

private:
    QSqlDatabase m_bancoDados;
};



#endif // PLANTAREPOSITORY_H
