--TEST--
Apache: virtual() in a PHP script included by SSI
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
<Files "page.shtml">
    SetOutputFilter INCLUDES
</Files>
EOT;

$code = [
    'page.shtml' => <<<EOT
    page
    <!--#include virtual="/included.php" -->
    end
    EOT . "\n",
    'included.php' => <<<EOT
    <?php
    echo "before\n";
    virtual('/static.txt');
    echo "between\n";
    virtual('/child.php');
    echo "after\n";
    EOT,
    'child.php' => <<<EOT
    <?php
    echo "child\n";
    EOT,
    'static.txt' => "static\n",
];

$tester = new Apache2Handler\Tester($cfg, $code);
$tester->start();
$tester->expectLogStartNotices();
$tester->request(uri: '/page.shtml')->expectBody([
    'page',
    'before',
    'static',
    'between',
    'child',
    'after',
    '',
    'end',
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
