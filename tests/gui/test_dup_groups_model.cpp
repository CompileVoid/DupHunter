#include <QtTest>

#include "dup_groups_model.h"
#include "duphunter/deduplication.h"
#include "duphunter/cli.h"

using namespace duphunter;

using namespace duphunter;

namespace {
DeduplicationResult makeFakeResult() {
    DeduplicationResult r;
    DuplicateGroup g1;
    g1.file_size = 2048;
    g1.files = {FileEntry{std::filesystem::path("D:/a/one.bin"), 2048},
                FileEntry{std::filesystem::path("D:/b/one_copy.bin"), 2048},
                FileEntry{std::filesystem::path("D:/c/one_more.bin"), 2048}};
    DuplicateGroup g2;
    g2.file_size = 5;
    g2.files = {FileEntry{std::filesystem::path("D:/a/tiny.txt"), 5},
                FileEntry{std::filesystem::path("D:/b/tiny.txt"), 5}};
    r.groups = {g1, g2};
    return r;
}
}  // namespace

class TestDupGroupsModel : public QObject {
    Q_OBJECT
private slots:
    void emptyResultGivesZeroRows();
    void flattensGroupsKeepFirst();
    void displayRoles();
    void rolesColored();
    void headers();
};

void TestDupGroupsModel::emptyResultGivesZeroRows() {
    DupGroupsModel m;
    QCOMPARE(m.rowCount({}), 0);
    QCOMPARE(m.columnCount({}), 4);
}

void TestDupGroupsModel::flattensGroupsKeepFirst() {
    DupGroupsModel m;
    m.setResult(makeFakeResult());
    QCOMPARE(m.rowCount({}), 5);

    QCOMPARE(m.data(m.index(0, 0)).toInt(), 1);
    QCOMPARE(m.data(m.index(0, 1)).toString(), QString("KEEP"));

    QCOMPARE(m.data(m.index(1, 1)).toString(), QString("DUP"));

    QCOMPARE(m.data(m.index(3, 0)).toInt(), 2);
    QCOMPARE(m.data(m.index(3, 1)).toString(), QString("KEEP"));
}

void TestDupGroupsModel::displayRoles() {
    DupGroupsModel m;
    m.setResult(makeFakeResult());
    QCOMPARE(m.data(m.index(0, 2)).toString(), QString("D:/a/one.bin"));
    QCOMPARE(m.data(m.index(0, 3)).toString(),
             QString::fromStdString(format_size(2048)));
}

void TestDupGroupsModel::rolesColored() {
    DupGroupsModel m;
    m.setResult(makeFakeResult());
    const auto keep = m.data(m.index(0, 1), Qt::ForegroundRole).value<QColor>();
    const auto dup  = m.data(m.index(1, 1), Qt::ForegroundRole).value<QColor>();
    QCOMPARE(keep, QColor(Qt::green));
    QCOMPARE(dup, QColor(Qt::red));
}

void TestDupGroupsModel::headers() {
    DupGroupsModel m;
    QCOMPARE(m.headerData(1, Qt::Horizontal).toString(), QString("Role"));
    QCOMPARE(m.headerData(3, Qt::Horizontal).toString(), QString("Size"));
}

QTEST_GUILESS_MAIN(TestDupGroupsModel)
#include "test_dup_groups_model.moc"