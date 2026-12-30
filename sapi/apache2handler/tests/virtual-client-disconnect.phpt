--TEST--
Apache: virtual() still runs after an ignored client disconnect
--EXTENSIONS--
sockets
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php
require_once "tester.inc";
$code = [
    'index.php' => <<<'EOT'
    <?php
    ignore_user_abort(true);
    echo str_repeat('A', 65536);
    flush();
    usleep(300000);
    for ($i = 0; $i < 32; $i++) {
        echo str_repeat('B', 65536);
        flush();
    }
    $result = virtual('/child.php');
    file_put_contents(__DIR__ . '/result', json_encode([$result, connection_aborted()]));
    EOT,
    'child.php' => '<?php file_put_contents(__DIR__ . "/child-ran", "yes");',
    'done.php' => '<?php echo "done";',
];
$tester = new Apache2Handler\Tester('', $code);
$tester->start();
$tester->expectLogStartNotices();
$stream = stream_socket_client('tcp://' . $tester->getAddr());
$socket = socket_import_stream($stream);
fwrite($stream, "GET /index.php HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n");
fread($stream, 128);
socket_set_option($socket, SOL_SOCKET, SO_LINGER, ['l_onoff' => 1, 'l_linger' => 0]);
fclose($stream);
$result = $tester->getDocRoot() . '/result';
for ($i = 0; $i < 100 && !file_exists($result); $i++) {
    usleep(50000);
    clearstatcache();
}
// The only prefork worker serves this after the first request has fully shut down.
$tester->request(uri: '/done.php')->expectBody('done');
if (!file_exists($result) || file_get_contents($result) !== '[true,1]'
        || !file_exists($tester->getDocRoot() . '/child-ran')) {
    $tester->error('virtual() did not run after the ignored disconnect');
}
$tester->terminate();
$tester->expectLogTerminatingNotices();
$tester->close();
?>
Done
--EXPECT--
Done
--CLEAN--
<?php require_once "tester.inc"; Apache2Handler\Tester::clean(); ?>
