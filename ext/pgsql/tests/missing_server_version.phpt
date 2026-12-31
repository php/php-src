--TEST--
pg_pconnect() and pg_get_notify() when the server omits server_version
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
fwrite($client, $message('R', pack('N', 0)) . $message('Z', 'I') . $message('A', pack('N', 1) . "channel\0payload\0"));
fread($client, 1);
PHP;

$process = proc_open([getenv('TEST_PHP_EXECUTABLE'), '-n', '-r', $server], [1 => ['pipe', 'w']], $pipes);
$port = (int) fgets($pipes[1]);

$dsn = "host=127.0.0.1 port=$port user=u dbname=d sslmode=disable gssencmode=disable";
pg_pconnect($dsn);
$db = pg_pconnect($dsn);
var_dump(pg_get_notify($db, PGSQL_ASSOC));
proc_terminate($process);
?>
--EXPECT--
array(2) {
  ["message"]=>
  string(7) "channel"
  ["pid"]=>
  int(1)
}
