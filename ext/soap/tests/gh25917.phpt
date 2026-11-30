--TEST--
GH-25917 (UAF on WSDL memory cache entry replaced while still used by a SoapClient)
--EXTENSIONS--
soap
--CREDITS--
xuziqiang98
--INI--
soap.wsdl_cache_enabled=1
soap.wsdl_cache_ttl=-1
--FILE--
<?php
$wsdl = __DIR__ . '/classmap.wsdl';
$client1 = new SoapClient($wsdl, ['cache_wsdl' => WSDL_CACHE_MEMORY]);
$client2 = new SoapClient($wsdl, ['cache_wsdl' => WSDL_CACHE_MEMORY]);
var_dump(count($client1->__getFunctions()));
unset($client1);
var_dump(count($client2->__getFunctions()));
unset($client2);
echo "Done", PHP_EOL;
?>
--EXPECT--
int(2)
int(2)
Done
