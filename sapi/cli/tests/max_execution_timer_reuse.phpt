--TEST--
Zend max execution timers keep firing when reused across requests on one thread
--ENV--
PHP_CLI_SERVER_WORKERS=
--INI--
allow_url_fopen=1
--SKIPIF--
<?php
include "skipif.inc";
if (PHP_OS !== 'Linux') {
    die("skip Linux only");
}
ob_start();
phpinfo(INFO_GENERAL);
if (!str_contains(ob_get_clean(), 'Zend Max Execution Timers => enabled')) {
    die("skip Zend max execution timers are disabled");
}
?>
--FILE--
<?php
include "php_cli_server.inc";
php_cli_server_start(<<<'PHP'
$request = $_GET['request'];
if ($request === 'busy') {
    while (true) {}
} elseif ($request === 'renew') {
    set_time_limit(2);
    usleep(1200000);
    set_time_limit(2);
    usleep(1200000);
} elseif ($request === 'cancel') {
    set_time_limit(0);
    usleep(1200000);
}
echo "ok\n";
PHP, cmd_args: ['-d', 'max_execution_time=1']);

/* A broken timer would leave the busy loop spinning; fail instead of hanging. */
$context = stream_context_create(['http' => ['ignore_errors' => true, 'timeout' => 10]]);
foreach (['busy', 'renew', 'cancel', 'idle', 'busy'] as $request) {
    $body = @file_get_contents("http://" . PHP_CLI_SERVER_ADDRESS . "/?request=$request", false, $context);
    if ($body === false) {
        echo "$request: no response\n";
    } elseif (preg_match('/Maximum execution time of 1 second exceeded/', $body)) {
        echo "$request: timed out\n";
    } else {
        echo "$request: ", trim($body), "\n";
    }
}
?>
--EXPECT--
busy: timed out
renew: ok
cancel: ok
idle: ok
busy: timed out
