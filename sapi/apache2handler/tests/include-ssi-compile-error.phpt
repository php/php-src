--TEST--
Apache: Compile error in the script included by SSI output filter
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
    function declared() {}
    function render() {
        echo "before\n";
        // The output is not buffered by the server so the script is included while it is written.
        echo str_repeat('A', 9000) . '<!--#include virtual="/redeclare.php" -->' . str_repeat('B', 9000) . "\n";
        include __DIR__ . '/included.php';
        echo "after\n";
    }
    render();
    EOT,
    'redeclare.php' => <<<EOT
    <?php
    function declared() {}
    echo "redeclare\n";
    EOT,
    'included.php' => <<<EOT
    <?php
    // The variable needs the symbol table of the including function.
    \$included = "included\n";
    echo \$included;
    EOT,
];

$tester = new Apache2Handler\Tester($cfg, $code);
$tester->start();
$tester->expectLogStartNotices();
$tester->request()->expectBody([
    'before',
    str_repeat('A', 9000) . str_repeat('B', 9000),
    'included',
    'after',
]);
$tester->request(uri: '/included.php')->expectBody('included');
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
