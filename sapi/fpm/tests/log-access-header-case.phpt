--TEST--
FPM: Access log finds response headers whatever the case of the name
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php

require_once "tester.inc";

$src = <<<EOT
<?php
header('X-Foo-Bar: no');
header('X-Foo: yes');
echo "OK";
EOT;

$cfg = <<<EOT
[global]
error_log = {{FILE:LOG}}
[unconfined]
listen = {{ADDR}}
access.log = {{FILE:LOG:ACC}}
access.format = "'%{Content-Type}o' '%{x-foo}o' '%{X-Foo}o' '%{Foo}o'"
pm = static
pm.max_children = 1
EOT;

$tester = new FPM\Tester($cfg, $src);
$tester->start();
$tester->expectLogStartNotices();
$tester->request()->expectBody('OK');
$tester->terminate();
$tester->close();
$tester->printAccessLog();

?>
Done
--EXPECT--
'text/html; charset=UTF-8' 'yes' 'yes' '-'
Done
--CLEAN--
<?php
require_once "tester.inc";
FPM\Tester::clean();
?>
