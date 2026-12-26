--TEST--
Apache: internal PHP filters configured by name are harmless
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php
require_once "tester.inc";
$cfg = <<<'EOT'
<Directory "{{DOCROOT}}">
    AllowOverride FileInfo
</Directory>
EOT;
$code = [
    '.htaccess' => "SetOutputFilter PHP_REQUEST_ERROR;PHP_DEFERRED_REQUEST;PHP_RESPONSE\n",
    'static.txt' => 'static',
    'index.php' => '<?php echo "php";',
];
$tester = new Apache2Handler\Tester($cfg, $code);
$tester->start();
$tester->expectLogStartNotices();
$tester->request(uri: '/static.txt')->expectStatus(200)->expectBody('static');
$tester->request()->expectStatus(200)->expectBody('php');
$tester->terminate();
$tester->expectLogTerminatingNotices();
$tester->close();
?>
Done
--EXPECT--
Done
--CLEAN--
<?php require_once "tester.inc"; Apache2Handler\Tester::clean(); ?>
