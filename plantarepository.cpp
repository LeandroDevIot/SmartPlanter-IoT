#include "plantarepository.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>

PlantaRepository::PlantaRepository(QSqlDatabase bancoDados) : m_bancoDados(bancoDados)
{

}
QList<Planta> PlantaRepository::listarTodas(bool &sucesso)
{
    QList<Planta> plantas;
    sucesso = false;

    QSqlQuery consulta(m_bancoDados);

    if(!consulta.exec("SELECT id, nome, nome_cientifico FROM plantas")){
        qDebug() << "Erro ao consultar plantas" << consulta.lastError().text();
        return plantas;
    }

    while (consulta.next()) {
        Planta planta;

        planta.id = consulta.value("id").toInt();
        planta.nome = consulta.value("nome").toString();
        planta.nomeCientifico = consulta.value("nome_cientifico").toString();
        plantas.append(planta);
    }
    sucesso = true;
    return plantas;
}