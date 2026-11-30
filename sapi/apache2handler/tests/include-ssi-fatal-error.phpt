--TEST--
Apache: Fatal error in the script included by SSI output filter
--SKIPIF--
<?php
include "skipif.inc";
Apache2Handler\Tester::skipIfModuleNotAvailable('include');
?>
--FILE--
<?php

require_once "tester.inc";

$cfg = <<<EOT
{{LOAD:include}}
<Directory "{{DOCROOT}}">
    Options +Includes
</Directory>
<Files "index.php">
    SetOutputFilter INCLUDES
</Files>
php_admin_flag display_errors Off
EOT;

$code = [
    'index.php' => <<<EOT
    <?php
    register_shutdown_function(function () {
        echo "shutdown\n";
    });
    echo "before\n";
    // The output is not buffered by the server so the script is included while it is written.
    echo str_repeat('A', 9000) . '<!--#include virtual="/fatal.php" -->' . str_repeat('B', 9000) . "\n";
    echo "after\n";
    EOT,
    'fatal.php' => <<<EOT
    <?php
    echo "fatal\n";
    trigger_error('fatal', E_USER_ERROR);
    EOT,
];

$tester = new Apache2Handler\Tester($cfg, $code);
$tester->start();
$tester->expectLogStartNotices();
$tester->request()->expectBody([
    'before',
    str_repeat('A', 9000) . 'fatal',
    str_repeat('B', 9000),
    'shutdown',
]);
$tester->request(uri: '/fatal.php')->expectBody('fatal');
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
