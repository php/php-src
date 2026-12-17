--TEST--
GHSA-m3cq-rxj5-32q9: attribute refs to a named global attribute still resolve
--EXTENSIONS--
soap
--FILE--
<?php
$client = new SoapClient(__DIR__ . '/GHSA-m3cq-rxj5-32q9/ref.wsdl', ['cache_wsdl' => WSDL_CACHE_NONE]);
var_dump($client->__getTypes());
?>
--EXPECT--
array(3) {
  [0]=>
  string(30) "struct first {
 string lang;
}"
  [1]=>
  string(31) "struct second {
 string lang;
}"
  [2]=>
  string(32) "struct grouped {
 string lang;
}"
}
