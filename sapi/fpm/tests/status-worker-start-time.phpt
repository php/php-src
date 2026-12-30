--TEST--
FPM: Full status reports the start time of a worker started after the pool
--SKIPIF--
<?php
include "skipif.inc";
if (!in_array(PHP_OS_FAMILY, ['Linux', 'BSD', 'Darwin'])) {
    die('skip ondemand requires epoll or kqueue');
}
?>
--FILE--
<?php

require_once "tester.inc";

$cfg = <<<EOT
[global]
error_log = {{FILE:LOG}}
[unconfined]
listen = {{ADDR}}
pm = ondemand
pm.max_children = 1
pm.status_path = /status
EOT;

$tester = new FPM\Tester($cfg);
$tester->start();
$tester->expectLogStartNotices();

// Ensure the first request starts a worker in a later second.
sleep(1);
$response = $tester->request(query: 'full&json', uri: '/status');
$status = json_decode($response->getBody('application/json'), true, flags: JSON_THROW_ON_ERROR);
$worker = $status['processes'][0];
var_dump($worker['start time'] > $status['start time']);
var_dump($worker['start time'] + $worker['start since'] === $status['start time'] + $status['start since']);

$tester->terminate();
$tester->expectLogTerminatingNotices();
$tester->close();
?>
--EXPECT--
bool(true)
bool(true)
--CLEAN--
<?php
require_once "tester.inc";
FPM\Tester::clean();
?>
