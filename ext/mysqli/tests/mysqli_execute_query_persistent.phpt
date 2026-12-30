--TEST--
mysqli_execute_query() error on a persistent connection
--EXTENSIONS--
mysqli
--SKIPIF--
<?php
require_once 'skipifconnectfailure.inc';
?>
--INI--
mysqli.allow_persistent=1
--FILE--
<?php
require_once 'connect.inc';

mysqli_report(MYSQLI_REPORT_OFF);

$link = my_mysqli_connect('p:' . $host, $user, $passwd, $db, $port, $socket);

var_dump($link->execute_query('some random gibberish'));
var_dump($link->errno);
var_dump($link->error_list[0]['errno'], $link->error_list[0]['sqlstate']);

print "done!";
?>
--EXPECT--
bool(false)
int(1064)
int(1064)
string(5) "42000"
done!
