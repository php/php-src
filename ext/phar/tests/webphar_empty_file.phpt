--TEST--
Phar::webPhar() serving an empty static file must not loop infinitely
--EXTENSIONS--
phar
--INI--
phar.readonly=0
--ENV--
SCRIPT_NAME=/webphar_empty_file.phar
REQUEST_URI=/webphar_empty_file.phar/empty.jpg
PATH_INFO=/empty.jpg
--FILE--
<?php
$pharFile = __DIR__ . '/webphar_empty_file.phar';
@unlink($pharFile);

$phar = new Phar($pharFile);
$phar['empty.jpg'] = '';
$phar->setStub("<?php Phar::webPhar(); __HALT_COMPILER();");
unset($phar);

include $pharFile;
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/webphar_empty_file.phar');
?>
--EXPECTHEADERS--
Content-type: image/jpeg
Content-length: 0
--EXPECT--
