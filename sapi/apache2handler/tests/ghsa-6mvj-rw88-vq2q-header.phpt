--TEST--
Apache: GHSA-6mvj-rw88-vq2q - ErrorDocument for rejected response header
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php

require_once "tester.inc";

$cfg = <<<EOT
ErrorDocument 500 /error.php
EOT;

$code = [
    'index.php' => <<<EOT
    <?php
    header('X-Test: ' . chr(1));
    echo "before\n";
    flush();
    echo "after\n";
    EOT,
    'error.php' => <<<EOT
    <?php
    echo "Error \$_SERVER[REDIRECT_STATUS]\n";
    EOT,
];

$tester = new Apache2Handler\Tester($cfg, $code);
$tester->start();
$tester->expectLogStartNotices();
$tester->request()->expectStatus(500)->expectBody('Error 500');
$tester->request(uri: '/error.php')->expectStatus(200);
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
