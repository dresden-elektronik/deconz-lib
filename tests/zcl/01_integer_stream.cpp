#include <catch2/catch_test_macros.hpp>
#include <QBuffer>
#include <QDataStream>
#include <QFile>
#include <QTemporaryDir>
#include "deconz/zcl.h"
#include "zcl_private.h"

using namespace deCONZ;

static const char *DATA_TYPES =
    "<zcl><datatypes>"
    "<datatype id=\"0x0a\" name=\"24-bit data\" shortname=\"dat24\" length=\"3\" ad=\"D\"></datatype>"
    "<datatype id=\"0x22\" name=\"Unsigned 24-bit integer\" shortname=\"u24\" length=\"3\" inval=\"0xffffff\" ad=\"A\"></datatype>"
    "<datatype id=\"0x25\" name=\"Unsigned 48-bit integer\" shortname=\"u48\" length=\"6\" inval=\"0xffffffffffff\" ad=\"A\"></datatype>"
    "<datatype id=\"0x26\" name=\"Unsigned 56-bit integer\" shortname=\"u56\" length=\"7\" inval=\"0xffffffffffffff\" ad=\"A\"></datatype>"
    "<datatype id=\"0x2a\" name=\"Signed 24-bit integer\" shortname=\"s24\" length=\"3\" inval=\"0x800000\" ad=\"A\"></datatype>"
    "<datatype id=\"0x2c\" name=\"Signed 40-bit integer\" shortname=\"s40\" length=\"5\" inval=\"0x8000000000\" ad=\"A\"></datatype>"
    "<datatype id=\"0x2d\" name=\"Signed 48-bit integer\" shortname=\"s48\" length=\"6\" inval=\"0x800000000000\" ad=\"A\"></datatype>"
    "<datatype id=\"0x2e\" name=\"Signed 56-bit integer\" shortname=\"s56\" length=\"7\" inval=\"0x80000000000000\" ad=\"A\"></datatype>"
    "</datatypes></zcl>";

static void loadDataTypes()
{
    static ZclMemory memory;
    static bool loaded = false;

    if (loaded)
    {
        return;
    }

    QTemporaryDir dir;
    QFile file(dir.filePath("datatypes.xml"));
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write(DATA_TYPES);
    file.close();
    zclDataBase()->load(file.fileName());
    loaded = true;
}

static QByteArray written(const ZclAttribute &attribute)
{
    QByteArray wire;
    QDataStream stream(&wire, QIODevice::WriteOnly);
    stream.setByteOrder(QDataStream::LittleEndian);
    REQUIRE(attribute.writeToStream(stream));
    return wire;
}

static bool readInto(ZclAttribute &attribute, const QByteArray &wire)
{
    QDataStream stream(wire);
    stream.setByteOrder(QDataStream::LittleEndian);
    return attribute.readFromStream(stream);
}

static ZclAttribute attributeOf(uint8_t type)
{
    return ZclAttribute(0x0000, type, QLatin1String("value"), ZclReadWrite, false);
}

TEST_CASE( "A negative int24 is written as three two's complement bytes", "[zcl]" )
{
    loadDataTypes();
    ZclAttribute attribute = attributeOf(Zcl24BitInt);
    attribute.setValue(qint64(-3));

    REQUIRE(written(attribute) == QByteArray::fromHex("fdffff"));
}

TEST_CASE( "Reading a negative int24 gives the negative value", "[zcl]" )
{
    loadDataTypes();
    ZclAttribute attribute = attributeOf(Zcl24BitInt);

    REQUIRE(readInto(attribute, QByteArray::fromHex("fdffff")));
    REQUIRE(attribute.numericValue().s64 == -3);
    REQUIRE(attribute.toVariant().toLongLong() == -3);
}

TEST_CASE( "Signed 24 to 56-bit limits survive a write and a read", "[zcl]" )
{
    loadDataTypes();
    const uint8_t types[] = { Zcl24BitInt, Zcl40BitInt, Zcl48BitInt, Zcl56BitInt };
    const int sizes[] = { 3, 5, 6, 7 };

    for (int i = 0; i < 4; i++)
    {
        const qint64 max = (qint64(1) << (sizes[i] * 8 - 1)) - 1;
        const qint64 values[] = { -1, max, -max - 1 };

        for (qint64 value : values)
        {
            ZclAttribute out = attributeOf(types[i]);
            out.setValue(value);
            const QByteArray wire = written(out);
            REQUIRE(wire.size() == sizes[i]);

            ZclAttribute in = attributeOf(types[i]);
            REQUIRE(readInto(in, wire));
            REQUIRE(in.numericValue().s64 == value);
        }
    }
}

TEST_CASE( "Unsigned and data values keep their bits", "[zcl]" )
{
    loadDataTypes();
    ZclAttribute u56 = attributeOf(Zcl56BitUint);
    REQUIRE(readInto(u56, QByteArray::fromHex("01020304050680")));
    REQUIRE(u56.numericValue().u64 == UINT64_C(0x80060504030201));
    REQUIRE(written(u56) == QByteArray::fromHex("01020304050680"));

    ZclAttribute dat24 = attributeOf(Zcl24BitData);
    dat24.setValue(quint64(0xABCDEF));
    REQUIRE(written(dat24) == QByteArray::fromHex("efcdab"));
}

TEST_CASE( "A frame shorter than the type is rejected", "[zcl]" )
{
    loadDataTypes();
    ZclAttribute attribute = attributeOf(Zcl24BitInt);

    REQUIRE_FALSE(readInto(attribute, QByteArray::fromHex("fdff")));
}

TEST_CASE( "A signed reportable change survives a write and a read", "[zcl]" )
{
    loadDataTypes();
    NumericUnion change{};
    change.s64 = -3;
    ZclAttribute out = attributeOf(Zcl24BitInt);
    out.setReportableChange(change);

    QByteArray wire;
    QDataStream writer(&wire, QIODevice::WriteOnly);
    writer.setByteOrder(QDataStream::LittleEndian);
    REQUIRE(out.writeReportableChangeToStream(writer));
    REQUIRE(wire == QByteArray::fromHex("fdffff"));

    ZclAttribute in = attributeOf(Zcl24BitInt);
    QDataStream reader(wire);
    reader.setByteOrder(QDataStream::LittleEndian);
    REQUIRE(in.readReportableChangeFromStream(reader));
    REQUIRE(in.reportableChange().s64 == -3);
}

TEST_CASE( "An unsigned 48-bit reportable change keeps its high bytes", "[zcl]" )
{
    loadDataTypes();
    ZclAttribute attribute = attributeOf(Zcl48BitUint);
    QDataStream reader(QByteArray::fromHex("0000000080ff"));
    reader.setByteOrder(QDataStream::LittleEndian);

    REQUIRE(attribute.readReportableChangeFromStream(reader));
    REQUIRE(attribute.reportableChange().u64 == UINT64_C(0xff8000000000));
}
