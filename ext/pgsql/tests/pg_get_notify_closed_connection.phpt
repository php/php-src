--TEST--
pg_get_notify() keeps the payload when the server closed the connection
--CREDITS--
David Carlier
--EXTENSIONS--
pgsql
--FILE--
<?php
$server = <<<'PHP'
$message = fn($type, $data) => $type . pack('N', strlen($data) + 4) . $data;
$server = stream_socket_server('tcp://127.0.0.1:0');
echo explode(':', stream_socket_get_name($server, false))[1], "\n";
$client = stream_socket_accept($server, 10);
fread($client, unpack('N', fread($client, 4))[1] - 4);
fwrite($client, $message('R', pack('N', 0)) . $message('S', "server_version\0" . "18.1\0")
    . $message('Z', 'I') . $message('A', pack('N', 1) . "channel\0payload\0"));
PHP;

$process = proc_open([getenv('TEST_PHP_EXECUTABLE'), '-n', '-r', $server], [1 => ['pipe', 'w']], $pipes);
$port = (int) fgets($pipes[1]);

$db = pg_connect("host=127.0.0.1 port=$port user=u dbname=d sslmode=disable gssencmode=disable");
proc_close($process);
var_dump(pg_get_notify($db, PGSQL_BOTH));
var_dump(pg_connection_status($db) === PGSQL_CONNECTION_BAD);
?>
--EXPECT--
array(6) {
  [0]=>
  string(7) "channel"
  [1]=>
  int(1)
  [2]=>
  string(7) "payload"
  ["message"]=>
  string(7) "channel"
  ["pid"]=>
  int(1)
  ["payload"]=>
  string(7) "payload"
}
bool(true)
