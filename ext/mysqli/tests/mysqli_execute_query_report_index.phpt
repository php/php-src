--TEST--
mysqli_execute_query() should report a missing index for all statements
--EXTENSIONS--
mysqli
--SKIPIF--
<?php
require_once 'skipifconnectfailure.inc';
?>
--FILE--
<?php
require 'table.inc';

mysqli_report(MYSQLI_REPORT_ALL);

try {
    $link->execute_query("UPDATE test SET label = ? WHERE label = ?", ['z', 'a']);
} catch (mysqli_sql_exception $e) {
    echo $e::class, ": ", $e->getMessage(), "\n";
}

try {
    $link->execute_query("SELECT id FROM test WHERE label = ?", ['b']);
} catch (mysqli_sql_exception $e) {
    echo $e::class, ": ", $e->getMessage(), "\n";
}

try {
    $link->execute_query("SELECT (SELECT label FROM test) FROM test WHERE label = ?", ['b']);
} catch (mysqli_sql_exception $e) {
    echo $e::class, ": ", $e->getMessage(), "\n";
    var_dump($e->getPrevious());
}

print "done!";
?>
--CLEAN--
<?php
require_once 'clean_table.inc';
?>
--EXPECT--
mysqli_sql_exception: No index used in query/prepared statement UPDATE test SET label = ? WHERE label = ?
mysqli_sql_exception: No index used in query/prepared statement SELECT id FROM test WHERE label = ?
mysqli_sql_exception: Subquery returns more than 1 row
NULL
done!
