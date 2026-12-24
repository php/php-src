--TEST--
GH-9722 (Setting opcache.preload in a pool's configuration is silently ignored)
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php

require_once "tester.inc";

$cfg = <<<EOT
[global]
error_log = {{FILE:LOG}}
[unconfined]
listen = {{ADDR}}
pm = static
pm.max_children = 1
catch_workers_output = yes
php_admin_value[opcache.preload] = /nonexistent/preload.php
EOT;

$code = <<<EOT
<?php
var_dump(ini_get('opcache.preload'));
EOT;

$tester = new FPM\Tester($cfg, $code);
$tester->start(iniEntries: [
    'opcache.enable' => '1',
    'opcache.log_verbosity_level' => '2',
]);
$tester->expectLogStartNotices();
$tester->expectLogPattern("/opcache.preload can only be set in php.ini or on the command line, not in an individual pool's configuration/");
echo $tester
    ->request()
    ->getBody();
$tester->terminate();
$tester->close();

?>
--EXPECT--
string(0) ""
--CLEAN--
<?php
require_once "tester.inc";
FPM\Tester::clean();
?>
