--TEST--
Apache: virtual() subrequests
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php

require_once "tester.inc";

$code = [
    'index.php' => <<<EOT
    <?php
    echo "before\n";
    var_dump(virtual('/included.php'));
    var_dump(virtual('/exit.php'));
    var_dump(virtual('/static.txt'));
    echo "after\n";
    EOT,
    'included.php' => <<<EOT
    <?php
    echo "included\n";
    EOT,
    'exit.php' => <<<EOT
    <?php
    echo "exit\n";
    exit;
    EOT,
    'static.txt' => "static\n",
];

$tester = new Apache2Handler\Tester(code: $code);
$tester->start();
$tester->expectLogStartNotices();
$tester->request()->expectBody([
    'before',
    'included',
    'bool(true)',
    'exit',
    'bool(true)',
    'static',
    'bool(true)',
    'after',
]);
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
