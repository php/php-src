--TEST--
Apache: virtual() fatal error in the included script
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php

require_once "tester.inc";

$cfg = <<<EOT
php_admin_flag display_errors Off
EOT;

$code = [
    'index.php' => <<<EOT
    <?php
    function deep(\$depth, \$fatal) {
        \$a = \$b = \$c = \$d = \$e = \$depth;
        if (\$depth) {
            return deep(\$depth - 1, \$fatal);
        }
        if (\$fatal) {
            trigger_error('fatal', E_USER_ERROR);
        }
    }
    register_shutdown_function(function () {
        echo "shutdown\n";
    });
    echo "before\n";
    virtual('/' . (\$_GET['include'] ?? 'fatal') . '.php');
    deep(20000, false);
    echo "after\n";
    EOT,
    'fatal.php' => <<<EOT
    <?php
    echo "fatal\n";
    deep(20000, true);
    EOT,
    'nested.php' => <<<EOT
    <?php
    echo "nested\n";
    virtual('/fatal.php');
    deep(20000, false);
    echo "nested after\n";
    EOT,
    'invalid.php' => <<<EOT
    <?php
    function deep() {}
    echo "invalid\n";
    EOT,
    'success.php' => <<<EOT
    <?php
    echo "success\n";
    EOT,
];

$tester = new Apache2Handler\Tester($cfg, $code);
$tester->start();
$tester->expectLogStartNotices();
$tester->request()->expectBody(['before', 'fatal', 'shutdown']);
$tester->request('include=nested')->expectBody(['before', 'nested', 'fatal', 'shutdown']);
// The request continues if nothing of the included script was executed.
$tester->request('include=invalid')->expectBody(['before', 'after', 'shutdown']);
$tester->request('include=success')->expectBody(['before', 'success', 'after', 'shutdown']);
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
