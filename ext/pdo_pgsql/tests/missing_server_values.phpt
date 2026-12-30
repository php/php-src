--TEST--
PDO_PGSQL: the server omits server_version and the name of a type
--EXTENSIONS--
pdo_pgsql
--FILE--
<?php
$server = <<<'PHP'
$message = fn($type, $data) => $type . pack('N', strlen($data) + 4) . $data;
$ready = $message('Z', 'I');
$end = $message('C', "SELECT 1\0") . $ready;
$server = stream_socket_server('tcp://127.0.0.1:0');
echo explode(':', stream_socket_get_name($server, false))[1], "\n";
$client = stream_socket_accept($server, 10);
fread($client, unpack('N', fread($client, 4))[1] - 4);
fwrite($client, $message('R', pack('N', 0)) . $ready);
while (fread($client, 1) === 'Q') {
    $query = fread($client, unpack('N', fread($client, 4))[1] - 4);
    if (str_contains($query, 'PG_TYPE')) {
        fwrite($client, $message('T', pack('n', 0)) . $message('D', pack('n', 0)) . $end);
    } else {
        fwrite($client, $message('T', pack('n', 1) . "x\0" . pack('NnNnNn', 0, 0, 99999, 0xffff, 0xffffffff, 0))
            . $message('D', pack('nN', 1, 1) . 'v') . $end);
    }
}
PHP;

$process = proc_open([getenv('TEST_PHP_EXECUTABLE'), '-n', '-r', $server], [1 => ['pipe', 'w']], $pipes);
$port = (int) fgets($pipes[1]);

$db = new PDO("pgsql:host=127.0.0.1;port=$port;dbname=d;sslmode=disable;gssencmode=disable", 'u', '', [PDO::ATTR_EMULATE_PREPARES => true]);
var_dump($db->getAttribute(PDO::ATTR_SERVER_VERSION));
var_dump(isset($db->query('SELECT x')->getColumnMeta(0)['native_type']));
unset($db);
proc_close($process);
?>
--EXPECT--
NULL
bool(false)
