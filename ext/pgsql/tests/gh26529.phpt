--TEST--
GH-26529 (pg_version() segfaults on a connection whose startup has not completed)
--EXTENSIONS--
pgsql
--CREDITS--
chibinz
--FILE--
<?php
$server = stream_socket_server('tcp://127.0.0.1:0');
$port = explode(':', stream_socket_get_name($server, false))[1];
$db = pg_connect("host=127.0.0.1 port=$port user=u dbname=d", PGSQL_CONNECT_ASYNC);
var_dump(pg_version($db)['server']);
?>
--EXPECT--
NULL
