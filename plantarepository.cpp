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

    if (!m_bancoDados.isOpen()) {
        qWarning() << "Banco de dados não está aberto ao listar plantas.";
        return plantas;
    }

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

bool PlantaRepository::obterCultivoAtivo(Cultivo &cultivo, bool &sucesso)
{
    sucesso = false;

    if (!m_bancoDados.isOpen()) {
        qWarning() << "Banco de dados não está aberto ao consultar cultivo ativo.";
        return false;
    }

    QSqlQuery consulta(m_bancoDados);

    QString sql = R"(
        SELECT
            c.id,
            c.fase_atual_id,
            p.nome AS planta_nome,
            c.data_inicio,
            f.nome AS fase_atual,
            c.status
        FROM cultivos c
        INNER JOIN plantas p
            ON p.id = c.planta_id
        LEFT JOIN fases_planta f
            ON f.id = c.fase_atual_id
        WHERE c.status = 'ATIVO'
        ORDER BY c.data_inicio DESC, c.id DESC
        LIMIT 1
    )";

    if (!consulta.exec(sql)) {
        qDebug() << "Erro ao consultar cultivo ativo:"
                 << consulta.lastError().text();
        return false;
    }

    sucesso = true;

    if (!consulta.next()) {
        return false;
    }

    cultivo.id = consulta.value("id").toInt();
    cultivo.faseAtualId = consulta.value("fase_atual_id").toInt();
    cultivo.plantaNome = consulta.value("planta_nome").toString();
    cultivo.dataInicio = consulta.value("data_inicio").toString();
    cultivo.faseAtual = consulta.value("fase_atual").toString();
    cultivo.status = consulta.value("status").toString();

    return true;
}



bool PlantaRepository::iniciarCultivo(
    int plantaId,
    const QString &identificacaoVaso,
    const QString &dataInicio)
{
    if (!m_bancoDados.isOpen()) {
        qWarning() << "Banco de dados não está aberto.";
        return false;
    }

    qDebug() << "Banco utilizado:"
             << m_bancoDados.databaseName();

    // Inicia transação
    if (!m_bancoDados.transaction()) {
        qWarning() << "Erro ao iniciar transação:"
                   << m_bancoDados.lastError().text();
        return false;
    }

    // 1. Busca a fase inicial da planta
    QSqlQuery consultaFase(m_bancoDados);

    consultaFase.prepare(R"(
        SELECT id
        FROM fases_planta
        WHERE planta_id = :planta_id
          AND nome = 'Germinação'
        LIMIT 1
    )");

    consultaFase.bindValue(":planta_id", plantaId);

    if (!consultaFase.exec() || !consultaFase.next()) {
        qWarning() << "Fase Germinação não encontrada:"
                   << consultaFase.lastError().text();

        m_bancoDados.rollback();
        return false;
    }

    int faseInicialId = consultaFase.value("id").toInt();

    // 1.1. Encerra histórico aberto e cultivos ativos anteriores para evitar duplicidade
    QSqlQuery encerrarHistorico(m_bancoDados);
    encerrarHistorico.prepare(R"(
        UPDATE historico_fases_cultivo
        SET data_fim = :data_fim
        WHERE data_fim IS NULL
          AND cultivo_id IN (SELECT id FROM cultivos WHERE status = 'ATIVO')
    )");
    encerrarHistorico.bindValue(":data_fim", dataInicio);

    if (!encerrarHistorico.exec()) {
        qWarning() << "Erro ao encerrar histórico anterior:"
                   << encerrarHistorico.lastError().text();
        m_bancoDados.rollback();
        return false;
    }

    QSqlQuery encerrarCultivos(m_bancoDados);
    if (!encerrarCultivos.exec("UPDATE cultivos SET status = 'ENCERRADO' WHERE status = 'ATIVO'")) {
        qWarning() << "Erro ao encerrar cultivos ativos anteriores:"
                   << encerrarCultivos.lastError().text();
        m_bancoDados.rollback();
        return false;
    }

    // 2. Insere o cultivo
    QSqlQuery consulta(m_bancoDados);

    consulta.prepare(R"(
        INSERT INTO cultivos (
            planta_id,
            identificacao_vaso,
            data_inicio,
            status,
            fase_atual_id
        )
        VALUES (
            :planta_id,
            :identificacao_vaso,
            :data_inicio,
            'ATIVO',
            :fase_atual_id
        )
    )");

    consulta.bindValue(":planta_id", plantaId);
    consulta.bindValue(":identificacao_vaso", identificacaoVaso);
    consulta.bindValue(":data_inicio", dataInicio);
    consulta.bindValue(":fase_atual_id", faseInicialId);

    if (!consulta.exec()) {
        qWarning() << "Erro ao iniciar cultivo:"
                   << consulta.lastError().text();

        m_bancoDados.rollback();
        return false;
    }

    // Recupera o ID do cultivo recém-criado
    int cultivoId = consulta.lastInsertId().toInt();

    // 3. Registra a primeira fase no histórico
    QSqlQuery consultaHistorico(m_bancoDados);

    consultaHistorico.prepare(R"(
        INSERT INTO historico_fases_cultivo (
            cultivo_id,
            fase_id,
            data_inicio,
            observacao
        )
        VALUES (
            :cultivo_id,
            :fase_id,
            :data_inicio,
            :observacao
        )
    )");

    consultaHistorico.bindValue(":cultivo_id", cultivoId);
    consultaHistorico.bindValue(":fase_id", faseInicialId);
    consultaHistorico.bindValue(":data_inicio", dataInicio);
    consultaHistorico.bindValue(
        ":observacao",
        "Início do cultivo - fase Germinação"
        );

    if (!consultaHistorico.exec()) {
        qWarning() << "Erro ao registrar histórico:"
                   << consultaHistorico.lastError().text();

        m_bancoDados.rollback();
        return false;
    }

    // 4. Confirma todas as operações
    if (!m_bancoDados.commit()) {
        qWarning() << "Erro ao confirmar transação:"
                   << m_bancoDados.lastError().text();

        m_bancoDados.rollback();
        return false;
    }

    qDebug() << "Cultivo cadastrado com sucesso. ID:"
             << cultivoId;

    qDebug() << "Fase inicial registrada: Germinação";

    return true;
}


QList<HistoricoFase> PlantaRepository::listarHistoricoFases(
    int cultivoId,
    bool &sucesso)
{
    QList<HistoricoFase> historico;

    sucesso = false;

    if (!m_bancoDados.isOpen()) {
        qWarning() << "Banco de dados não está aberto ao listar histórico.";
        return historico;
    }

    QSqlQuery consulta(m_bancoDados);

    consulta.prepare(R"(
        SELECT
            h.id,
            h.cultivo_id,
            h.fase_id,
            f.nome AS nome_fase,
            h.data_inicio,
            h.data_fim,
            h.observacao
        FROM historico_fases_cultivo h
        INNER JOIN fases_planta f
            ON f.id = h.fase_id
        WHERE h.cultivo_id = :cultivo_id
        ORDER BY h.data_inicio ASC, h.id ASC
    )");

    consulta.bindValue(":cultivo_id", cultivoId);

    if (!consulta.exec()) {
        qDebug() << "Erro ao consultar histórico:"
                 << consulta.lastError().text();

        return historico;
    }

    while (consulta.next()) {
        HistoricoFase fase;

        fase.id = consulta.value("id").toInt();
        fase.cultivoId = consulta.value("cultivo_id").toInt();
        fase.faseId = consulta.value("fase_id").toInt();
        fase.nomeFase = consulta.value("nome_fase").toString();
        fase.dataInicio = consulta.value("data_inicio").toString();
        fase.dataFim = consulta.value("data_fim").toString();
        fase.observacao = consulta.value("observacao").toString();

        historico.append(fase);
    }

    sucesso = true;

    return historico;
}


bool PlantaRepository::obterParametrosFase(
    int faseId,
    ParametrosFase &parametros,
    bool &sucesso)
{
    sucesso = false;
    parametros.dadosValidos = false;

    if (!m_bancoDados.isOpen()) {
        qWarning() << "Banco de dados não está aberto ao consultar parâmetros da fase.";
        return false;
    }

    QSqlQuery query(m_bancoDados);

    query.prepare(
        "SELECT "
        "temperatura_min, temperatura_ideal, temperatura_max, "
        "umidade_ar_min, umidade_ar_ideal, umidade_ar_max, "
        "umidade_solo_min, umidade_solo_ideal, umidade_solo_max, "
        "luminosidade_min, luminosidade_ideal, luminosidade_max, "
        "fotoperiodo_horas "
        "FROM parametros_fase "
        "WHERE fase_id = :faseId"
        );

    query.bindValue(":faseId", faseId);

    if (!query.exec()) {
        qDebug() << "Erro ao consultar parâmetros da fase:"
                 << query.lastError().text();
        return false;
    }

    sucesso = true;

    if (!query.next()) {
        qDebug() << "Nenhum parâmetro encontrado para a fase:"
                 << faseId;
        return false;
    }

    // Verifica se todos os campos possuem valores.
    for (int coluna = 0; coluna < 13; coluna++) {
        if (query.isNull(coluna)) {
            qDebug() << "Parâmetro não preenchido. Coluna:"
                     << coluna;
            return false;
        }
    }

    parametros.faseId = faseId;

    parametros.temperaturaMin = query.value(0).toDouble();
    parametros.temperaturaIdeal = query.value(1).toDouble();
    parametros.temperaturaMax = query.value(2).toDouble();

    parametros.umidadeArMin = query.value(3).toDouble();
    parametros.umidadeArIdeal = query.value(4).toDouble();
    parametros.umidadeArMax = query.value(5).toDouble();

    parametros.umidadeSoloMin = query.value(6).toDouble();
    parametros.umidadeSoloIdeal = query.value(7).toDouble();
    parametros.umidadeSoloMax = query.value(8).toDouble();

    parametros.luminosidadeMin = query.value(9).toDouble();
    parametros.luminosidadeIdeal = query.value(10).toDouble();
    parametros.luminosidadeMax = query.value(11).toDouble();

    parametros.fotoperiodoHoras = query.value(12).toDouble();

    parametros.dadosValidos = true;

    qDebug() << "Parâmetros da fase carregados:" << faseId;

    sucesso = true;
    return true;
}

bool PlantaRepository::inicializarTabelaHistoricoBomba()
{
    if (!m_bancoDados.isOpen()) {
        qWarning() << "Banco de dados não está aberto ao criar tabela historico_bomba.";
        return false;
    }

    QSqlQuery query(m_bancoDados);
    const QString sqlTabela = R"(
        CREATE TABLE IF NOT EXISTS historico_bomba (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            cultivo_id INTEGER,
            timestamp_ms INTEGER NOT NULL,
            estado INTEGER NOT NULL
        )
    )";

    if (!query.exec(sqlTabela)) {
        qWarning() << "Erro ao criar tabela historico_bomba:"
                   << query.lastError().text();
        return false;
    }

    query.exec("CREATE INDEX IF NOT EXISTS idx_historico_bomba_ts ON historico_bomba(timestamp_ms)");
    return true;
}

bool PlantaRepository::registrarEventoBomba(int cultivoId, qint64 timestampMs, bool ligada)
{
    if (!m_bancoDados.isOpen()) {
        return false;
    }

    QSqlQuery query(m_bancoDados);
    query.prepare(R"(
        INSERT INTO historico_bomba (cultivo_id, timestamp_ms, estado)
        VALUES (:cultivo_id, :timestamp_ms, :estado)
    )");
    query.bindValue(":cultivo_id", cultivoId > 0 ? QVariant(cultivoId) : QVariant());
    query.bindValue(":timestamp_ms", timestampMs);
    query.bindValue(":estado", ligada ? 1 : 0);

    if (!query.exec()) {
        qWarning() << "Erro ao salvar evento da bomba no SQLite:"
                   << query.lastError().text();
        return false;
    }

    // Mantém apenas os últimos 7 dias para não crescer indefinidamente no cartão SD
    const qint64 seteDiasAtras = timestampMs - (7LL * 24LL * 3600LL * 1000LL);
    QSqlQuery limpar(m_bancoDados);
    limpar.prepare("DELETE FROM historico_bomba WHERE timestamp_ms < :limite");
    limpar.bindValue(":limite", seteDiasAtras);
    limpar.exec();

    return true;
}

QList<QPair<qint64, int>> PlantaRepository::carregarHistoricoBomba(
    qint64 desdeTimestampMs,
    bool &sucesso)
{
    QList<QPair<qint64, int>> eventos;
    sucesso = false;

    if (!m_bancoDados.isOpen()) {
        return eventos;
    }

    // 1. Busca o último estado imediatamente anterior ao início da janela (âncora esquerda)
    QSqlQuery ancora(m_bancoDados);
    ancora.prepare(R"(
        SELECT timestamp_ms, estado
        FROM historico_bomba
        WHERE timestamp_ms <= :desde
        ORDER BY timestamp_ms DESC, id DESC
        LIMIT 1
    )");
    ancora.bindValue(":desde", desdeTimestampMs);

    if (ancora.exec() && ancora.next()) {
        eventos.append(qMakePair(
            ancora.value(0).toLongLong(),
            ancora.value(1).toInt()));
    }

    // 2. Busca todos os eventos dentro da janela
    QSqlQuery query(m_bancoDados);
    query.prepare(R"(
        SELECT timestamp_ms, estado
        FROM historico_bomba
        WHERE timestamp_ms > :desde
        ORDER BY timestamp_ms ASC, id ASC
    )");
    query.bindValue(":desde", desdeTimestampMs);

    if (!query.exec()) {
        qWarning() << "Erro ao carregar histórico da bomba:"
                   << query.lastError().text();
        return eventos;
    }

    while (query.next()) {
        eventos.append(qMakePair(
            query.value(0).toLongLong(),
            query.value(1).toInt()));
    }

    sucesso = true;
    return eventos;
}
