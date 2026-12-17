--TEST--
Apache: Basic request
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php

require_once "tester.inc";

$code = <<<EOT
<?php
header('X-Test: basic');
echo "Test \$_GET[name] ", php_sapi_name(), "\n";
EOT;

$tester = new Apache2Handler\Tester(code: $code);
$tester->start();
$tester->expectLogStartNotices();
$tester->request('name=query')
    ->expectStatus(200)
    ->expectHeader('X-Test', 'basic')
    ->expectBody('Test query apache2handler');
$tester->terminate();
$tester->expectLogTerminatingNotices();
$tester->close();

?>
Done
--EXPECT--
Done
--CLEAN--
<?php
require_once "tester.inc";
Apache2Handler\Tester::clean();
?>
