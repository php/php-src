--TEST--
GH-26202 (Stream notification callback closing the stream while it is being read)
--INI--
allow_url_fopen=1
--CONFLICTS--
server
--FILE--
<?php
$serverCode = <<<'CODE'
header("Content-Length: 20000");
flush();
usleep(200 * 1000);
echo str_repeat('A', 20000);
CODE;

include __DIR__."/../../../../sapi/cli/tests/php_cli_server.inc";
php_cli_server_start($serverCode, null, []);

$armed = false;
$context = stream_context_create([], ['notification' => function ($code) use (&$fp, &$armed) {
    if ($code === STREAM_NOTIFY_PROGRESS && $armed) {
        $armed = false;
        var_dump(fclose($fp));
    }
}]);

$fp = fopen("http://" . PHP_CLI_SERVER_ADDRESS, "r", false, $context);
$armed = true;
var_dump(strlen(fread($fp, 8192)) > 0);
fclose($fp);
echo "Done\n";
?>
--EXPECTF--
Warning: fclose(): %s in %s on line %d
bool(false)
bool(true)
Done
