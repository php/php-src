--TEST--
Apache: ErrorDocument handled by PHP
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php

require_once "tester.inc";

$cfg = <<<EOT
ErrorDocument 404 /error.php
EOT;

$code = [
    'error.php' => <<<EOT
    <?php
    echo "Error \$_SERVER[REDIRECT_STATUS] \$_SERVER[REDIRECT_URL]\n";
    EOT,
];

$tester = new Apache2Handler\Tester($cfg, $code);
$tester->start();
$tester->expectLogStartNotices();
$tester->request(uri: '/missing.php')
    ->expectStatus(404)
    ->expectBody('Error 404 /missing.php');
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
