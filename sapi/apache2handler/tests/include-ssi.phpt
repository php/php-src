--TEST--
Apache: PHP scripts included by SSI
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
<FilesMatch "^(filtered\.php|page\.shtml)$">
    SetOutputFilter INCLUDES
</FilesMatch>
EOT;

$code = [
    'index.php' => <<<EOT
    <?php
    echo "before\n";
    virtual('/page.shtml');
    echo "after\n";
    EOT,
    'filtered.php' => <<<EOT
    <?php
    echo "before\n";
    echo '<!--#include virtual="/included.php" -->';
    flush();
    echo "after\n";
    EOT,
    'page.shtml' => <<<EOT
    page
    <!--#include virtual="/included.php" -->
    EOT . "\n",
    'included.php' => <<<EOT
    <?php
    echo "included\n";
    EOT,
];

$tester = new Apache2Handler\Tester($cfg, $code);
$tester->start();
$tester->expectLogStartNotices();
$tester->request()->expectBody([
    'before',
    'page',
    'included',
    '',
    'after',
]);
$tester->request(uri: '/filtered.php')->expectBody([
    'before',
    'included',
    'after',
]);
$tester->request(uri: '/page.shtml')->expectBody([
    'page',
    'included',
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
