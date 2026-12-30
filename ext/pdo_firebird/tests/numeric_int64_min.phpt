--TEST--
PDO_Firebird: NUMERIC and DECIMAL values at the lower BIGINT limit
--EXTENSIONS--
pdo_firebird
--SKIPIF--
<?php require('skipif.inc'); ?>
--XLEAK--
A bug in firebird causes a memory leak when calling `isc_attach_database()`.
See https://github.com/FirebirdSQL/firebird/issues/7849
--FILE--
<?php
require 'testdb.inc';

$dbh = getDbConnection();
$dbh->setAttribute(PDO::ATTR_ERRMODE, PDO::ERRMODE_EXCEPTION);

$row = $dbh->query(<<<'SQL'
    SELECT
        CAST(-92233720368547758.08 AS NUMERIC(18,2)) AS N2_MIN,
        CAST(-92233720368547758.07 AS NUMERIC(18,2)) AS N2_MIN_1,
        CAST(92233720368547758.07 AS NUMERIC(18,2)) AS N2_MAX,
        CAST(-922337203685477.5808 AS DECIMAL(18,4)) AS D4_MIN,
        CAST(-1.05 AS NUMERIC(18,2)) AS N2_SMALL,
        CAST(-0.05 AS NUMERIC(18,2)) AS N2_FRACTION
    FROM RDB$DATABASE
SQL)->fetch(PDO::FETCH_ASSOC);

var_dump($row);
?>
--EXPECT--
array(6) {
  ["N2_MIN"]=>
  string(21) "-92233720368547758.08"
  ["N2_MIN_1"]=>
  string(21) "-92233720368547758.07"
  ["N2_MAX"]=>
  string(20) "92233720368547758.07"
  ["D4_MIN"]=>
  string(21) "-922337203685477.5808"
  ["N2_SMALL"]=>
  string(5) "-1.05"
  ["N2_FRACTION"]=>
  string(5) "-0.05"
}
