# XMB font glyphs (Sony private use)

paf text (PhText) and XMB notifications (`vshtask_notify`) draw these. In
C, write the UTF-8 bytes, e.g. `"\xEF\xA2\x81"` for Cross. Source: the
`imagefont_PS3.xlsx` list; pictures of every glyph:
[PS3 Dev Wiki, XMB Fonts: imagefont.bin](https://www.psdevwiki.com/ps3/XMB_Fonts#imagefont.bin).
Checked so far: F880-F888, F88B, F8B3, F8A6, F69F (paf text and
notifications, RPCS3 4.92; buttons also on a 4.84 console).

"Since" is the first firmware with the glyph; all are on 4.84 except F89F
(custom fonts only). Names are descriptions of the pictures, not Sony's.

| Code | UTF-8 | Since | Picture |
|---|---|---|---|
| U+F880 | `EFA280` | 1.90+ | Circle |
| U+F881 | `EFA281` | 1.90+ | Cross |
| U+F882 | `EFA282` | 1.90+ | Square |
| U+F883 | `EFA283` | 1.90+ | Triangle |
| U+F884 | `EFA284` | 1.90+ | Up |
| U+F885 | `EFA285` | 1.90+ | Down |
| U+F886 | `EFA286` | 1.90+ | Left |
| U+F887 | `EFA287` | 1.90+ | Right |
| U+F888 | `EFA288` | 1.90+ | L1 |
| U+F889 | `EFA289` | 1.90+ | L2 |
| U+F88A | `EFA28A` | 1.90+ | L3 |
| U+F88B | `EFA28B` | 1.90+ | R1 |
| U+F88C | `EFA28C` | 1.90+ | R2 |
| U+F88D | `EFA28D` | 1.90+ | R3 |
| U+F88E | `EFA28E` | 1.90+ | SELECT |
| U+F88F | `EFA28F` | 1.90+ | START |
| U+F892 | `EFA292` | 1.90+ | PS button |
| U+F893 | `EFA293` | 1.90+ | L2 + left |
| U+F894 | `EFA294` | 1.90+ | R2 + right |
| U+F895 | `EFA295` | 4.60+ | PlayStation logo |
| U+F896 | `EFA296` | 4.60+ | PS4 |
| U+F897 | `EFA297` | 4.60+ | PS3 |
| U+F898 | `EFA298` | 4.60+ | PS Vita |
| U+F899 | `EFA299` | 4.60+ | PSP |
| U+F89A | `EFA29A` | 4.60+ | PSN |
| U+F89B | `EFA29B` | 4.60+ | PS Store (?) |
| U+F89C | `EFA29C` | 4.60+ | PS Store bag |
| U+F89D | `EFA29D` | 4.60+ | PS Plus |
| U+F89E | `EFA29E` | 4.60+ | PS Move (?) |
| U+F89F | `EFA29F` | custom v001 : PS2 logo (from the Vita) | PS2 (custom font only) |
| U+F8A0 | `EFA2A0` | 2.50+ | mute |
| U+F8A1 | `EFA2A1` | 2.50+ | volume 1 |
| U+F8A2 | `EFA2A2` | 2.50+ | volume 2 |
| U+F8A3 | `EFA2A3` | 2.50+ | volume 3 |
| U+F8A4 | `EFA2A4` | 2.50+ | mic muted |
| U+F8A5 | `EFA2A5` | 2.50+ | HQ |
| U+F8A6 | `EFA2A6` | 2.50+ | arrow right |
| U+F8A7 | `EFA2A7` | 2.50+ | battery empty |
| U+F8A8 | `EFA2A8` | 2.50+ | battery 1 |
| U+F8A9 | `EFA2A9` | 2.50+ | battery 2 |
| U+F8AA | `EFA2AA` | 2.50+ | battery 3 |
| U+F8AB | `EFA2AB` | 2.50+ | battery full |
| U+F8AC | `EFA2AC` | 2.50+ | trophy bronze |
| U+F8AD | `EFA2AD` | 2.50+ | trophy silver |
| U+F8AE | `EFA2AE` | 2.50+ | trophy gold |
| U+F8AF | `EFA2AF` | 2.50+ | trophy platinum |
| U+F8B0 | `EFA2B0` | 2.50+ | Caps |
| U+F8B1 | `EFA2B1` | 2.50+ | Maj |
| U+F8B2 | `EFA2B2` | 2.50+ | keyboard |
| U+F8B3 | `EFA2B3` | 2.50+ | pointing hand (menu selector) |
| U+F8B4 | `EFA2B4` | 2.50+ | target |
| U+F8B5 | `EFA2B5` | 2.50+ | blue dot |
| U+F8B6 | `EFA2B6` | 3.50+ | PS Plus (gold) |
| U+F8B7 | `EFA2B7` | 3.70+ | headset |
| U+F8B8 | `EFA2B8` | 3.70+ | PS Move (?) |
| U+F400 | `EF9080` | 1.90+ |  |
| U+F401 | `EF9081` | 1.90+ |  |
| U+F402 | `EF9082` | 1.90+ |  |
| U+F403 | `EF9083` | 1.90+ |  |
| U+F404 | `EF9084` | 1.90+ |  |
| U+F405 | `EF9085` | 1.90+ |  |
| U+F406 | `EF9086` | 1.90+ |  |
| U+F407 | `EF9087` | 1.90+ |  |
| U+F408 | `EF9088` | 1.90+ |  |
| U+F409 | `EF9089` | 1.90+ |  |
| U+F40A | `EF908A` | 1.90+ |  |
| U+F40B | `EF908B` | 1.90+ |  |
| U+F40C | `EF908C` | 1.90+ |  |
| U+F40D | `EF908D` | 1.90+ |  |
| U+F40E | `EF908E` | 1.90+ |  |
| U+F40F | `EF908F` | 1.90+ |  |
| U+F410 | `EF9090` | 1.90+ |  |
| U+F411 | `EF9091` | 1.90+ |  |
| U+F412 | `EF9092` | 1.90+ |  |
| U+F413 | `EF9093` | 1.90+ |  |
| U+F414 | `EF9094` | 1.90+ |  |
| U+F415 | `EF9095` | 1.90+ |  |
| U+F416 | `EF9096` | 1.90+ |  |
| U+F417 | `EF9097` | 1.90+ |  |
| U+F418 | `EF9098` | 1.90+ |  |
| U+F41B | `EF909B` | 1.90+ |  |
| U+F41C | `EF909C` | 1.90+ |  |
| U+F41D | `EF909D` | 1.90+ |  |
| U+F41E | `EF909E` | 1.90+ |  |
| U+F41F | `EF909F` | 1.90+ |  |
| U+F420 | `EF90A0` | 1.90+ |  |
| U+F421 | `EF90A1` | 1.90+ |  |
| U+F440 | `EF9180` | 1.90+ |  |
| U+F441 | `EF9181` | 1.90+ |  |
| U+F442 | `EF9182` | 1.90+ |  |
| U+F443 | `EF9183` | 1.90+ |  |
| U+F444 | `EF9184` | 1.90+ |  |
| U+F445 | `EF9185` | 1.90+ |  |
| U+F446 | `EF9186` | 1.90+ |  |
| U+F447 | `EF9187` | 1.90+ |  |
| U+F448 | `EF9188` | 1.90+ |  |
| U+F449 | `EF9189` | 1.90+ |  |
| U+F44A | `EF918A` | 1.90+ |  |
| U+F44B | `EF918B` | 1.90+ |  |
| U+F44C | `EF918C` | 1.90+ |  |
| U+F44D | `EF918D` | 1.90+ |  |
| U+F44E | `EF918E` | 1.90+ |  |
| U+F460 | `EF91A0` | 1.90+ |  |
| U+F461 | `EF91A1` | 1.90+ |  |
| U+F462 | `EF91A2` | 1.90+ |  |
| U+F463 | `EF91A3` | 1.90+ |  |
| U+F464 | `EF91A4` | 1.90+ |  |
| U+F465 | `EF91A5` | 1.90+ |  |
| U+F466 | `EF91A6` | 1.90+ |  |
| U+F467 | `EF91A7` | 1.90+ |  |
| U+F468 | `EF91A8` | 1.90+ | ! |
| U+F469 | `EF91A9` | 1.90+ | !! |
| U+F46A | `EF91AA` | 1.90+ | ? |
| U+F46B | `EF91AB` | 1.90+ | ?! |
| U+F46D | `EF91AD` | 1.90+ |  |
| U+F46E | `EF91AE` | 1.90+ |  |
| U+F46F | `EF91AF` | 1.90+ |  |
| U+F470 | `EF91B0` | 1.90+ |  |
| U+F471 | `EF91B1` | 1.90+ |  |
| U+F472 | `EF91B2` | 1.90+ |  |
| U+F473 | `EF91B3` | 1.90+ |  |
| U+F476 | `EF91B6` | 1.90+ |  |
| U+F477 | `EF91B7` | 1.90+ |  |
| U+F478 | `EF91B8` | 1.90+ |  |
| U+F479 | `EF91B9` | 1.90+ |  |
| U+F47A | `EF91BA` | 1.90+ |  |
| U+F47B | `EF91BB` | 1.90+ |  |
| U+F47C | `EF91BC` | 1.90+ |  |
| U+F47D | `EF91BD` | 1.90+ |  |
| U+F48D | `EF928D` | 1.90+ |  |
| U+F48E | `EF928E` | 1.90+ |  |
| U+F48F | `EF928F` | 1.90+ |  |
| U+F490 | `EF9290` | 1.90+ |  |
| U+F493 | `EF9293` | 1.90+ |  |
| U+F494 | `EF9294` | 1.90+ |  |
| U+F495 | `EF9295` | 1.90+ |  |
| U+F49F | `EF929F` | 1.90+ |  |
| U+F4A0 | `EF92A0` | 1.90+ |  |
| U+F4A1 | `EF92A1` | 1.90+ |  |
| U+F4A2 | `EF92A2` | 1.90+ |  |
| U+F4A3 | `EF92A3` | 1.90+ |  |
| U+F4A4 | `EF92A4` | 1.90+ |  |
| U+F4A5 | `EF92A5` | 1.90+ |  |
| U+F4A6 | `EF92A6` | 1.90+ |  |
| U+F4A8 | `EF92A8` | 1.90+ |  |
| U+F4A9 | `EF92A9` | 1.90+ |  |
| U+F4B7 | `EF92B7` | 1.90+ |  |
| U+F4B8 | `EF92B8` | 1.90+ |  |
| U+F4B9 | `EF92B9` | 1.90+ |  |
| U+F4BA | `EF92BA` | 1.90+ |  |
| U+F4BB | `EF92BB` | 1.90+ |  |
| U+F4BC | `EF92BC` | 1.90+ |  |
| U+F4BD | `EF92BD` | 1.90+ |  |
| U+F4BE | `EF92BE` | 1.90+ |  |
| U+F4D0 | `EF9390` | 1.90+ |  |
| U+F4D1 | `EF9391` | 1.90+ |  |
| U+F4D2 | `EF9392` | 1.90+ |  |
| U+F4D3 | `EF9393` | 1.90+ |  |
| U+F4D6 | `EF9396` | 1.90+ |  |
| U+F4D7 | `EF9397` | 1.90+ |  |
| U+F4D8 | `EF9398` | 1.90+ |  |
| U+F4D9 | `EF9399` | 1.90+ |  |
| U+F4DA | `EF939A` | 1.90+ |  |
| U+F4DB | `EF939B` | 1.90+ |  |
| U+F4DC | `EF939C` | 1.90+ |  |
| U+F4DD | `EF939D` | 1.90+ |  |
| U+F4DE | `EF939E` | 1.90+ |  |
| U+F4DF | `EF939F` | 1.90+ |  |
| U+F4F0 | `EF93B0` | 1.90+ |  |
| U+F4F1 | `EF93B1` | 1.90+ |  |
| U+F4F2 | `EF93B2` | 1.90+ |  |
| U+F4F3 | `EF93B3` | 1.90+ |  |
| U+F4F4 | `EF93B4` | 1.90+ |  |
| U+F4F5 | `EF93B5` | 1.90+ |  |
| U+F4F6 | `EF93B6` | 1.90+ |  |
| U+F4F7 | `EF93B7` | 1.90+ |  |
| U+F4F8 | `EF93B8` | 1.90+ |  |
| U+F504 | `EF9484` | 1.90+ |  |
| U+F505 | `EF9485` | 1.90+ |  |
| U+F506 | `EF9486` | 1.90+ |  |
| U+F507 | `EF9487` | 1.90+ |  |
| U+F508 | `EF9488` | 1.90+ |  |
| U+F509 | `EF9489` | 1.90+ |  |
| U+F50A | `EF948A` | 1.90+ |  |
| U+F50B | `EF948B` | 1.90+ |  |
| U+F517 | `EF9497` | 1.90+ |  |
| U+F526 | `EF94A6` | 1.90+ |  |
| U+F527 | `EF94A7` | 1.90+ |  |
| U+F528 | `EF94A8` | 1.90+ |  |
| U+F529 | `EF94A9` | 1.90+ |  |
| U+F52A | `EF94AA` | 1.90+ |  |
| U+F52B | `EF94AB` | 1.90+ |  |
| U+F52C | `EF94AC` | 1.90+ |  |
| U+F52D | `EF94AD` | 1.90+ |  |
| U+F52E | `EF94AE` | 1.90+ |  |
| U+F52F | `EF94AF` | 1.90+ |  |
| U+F530 | `EF94B0` | 1.90+ |  |
| U+F531 | `EF94B1` | 1.90+ |  |
| U+F53B | `EF94BB` | 1.90+ |  |
| U+F53C | `EF94BC` | 1.90+ |  |
| U+F53D | `EF94BD` | 1.90+ |  |
| U+F53E | `EF94BE` | 1.90+ |  |
| U+F53F | `EF94BF` | 1.90+ |  |
| U+F540 | `EF9580` | 1.90+ |  |
| U+F541 | `EF9581` | 1.90+ |  |
| U+F542 | `EF9582` | 1.90+ |  |
| U+F543 | `EF9583` | 1.90+ |  |
| U+F544 | `EF9584` | 1.90+ |  |
| U+F545 | `EF9585` | 1.90+ |  |
| U+F555 | `EF9595` | 1.90+ |  |
| U+F556 | `EF9596` | 1.90+ |  |
| U+F557 | `EF9597` | 1.90+ |  |
| U+F558 | `EF9598` | 1.90+ |  |
| U+F559 | `EF9599` | 1.90+ |  |
| U+F55A | `EF959A` | 1.90+ |  |
| U+F55B | `EF959B` | 1.90+ |  |
| U+F55C | `EF959C` | 1.90+ |  |
| U+F56C | `EF95AC` | 1.90+ |  |
| U+F56D | `EF95AD` | 1.90+ |  |
| U+F56E | `EF95AE` | 1.90+ |  |
| U+F56F | `EF95AF` | 1.90+ |  |
| U+F570 | `EF95B0` | 1.90+ |  |
| U+F571 | `EF95B1` | 1.90+ |  |
| U+F572 | `EF95B2` | 1.90+ |  |
| U+F573 | `EF95B3` | 1.90+ |  |
| U+F574 | `EF95B4` | 1.90+ |  |
| U+F595 | `EF9695` | 1.90+ |  |
| U+F596 | `EF9696` | 1.90+ |  |
| U+F597 | `EF9697` | 1.90+ |  |
| U+F598 | `EF9698` | 1.90+ |  |
| U+F599 | `EF9699` | 1.90+ |  |
| U+F59A | `EF969A` | 1.90+ |  |
| U+F59B | `EF969B` | 1.90+ |  |
| U+F59C | `EF969C` | 1.90+ |  |
| U+F59D | `EF969D` | 1.90+ |  |
| U+F59E | `EF969E` | 1.90+ |  |
| U+F59F | `EF969F` | 1.90+ |  |
| U+F5A0 | `EF96A0` | 1.90+ |  |
| U+F5A1 | `EF96A1` | 1.90+ |  |
| U+F5A2 | `EF96A2` | 1.90+ |  |
| U+F5B4 | `EF96B4` | 1.90+ |  |
| U+F5B5 | `EF96B5` | 1.90+ |  |
| U+F5B6 | `EF96B6` | 1.90+ |  |
| U+F5B7 | `EF96B7` | 1.90+ |  |
| U+F5B8 | `EF96B8` | 1.90+ |  |
| U+F5B9 | `EF96B9` | 1.90+ |  |
| U+F5BA | `EF96BA` | 1.90+ |  |
| U+F5BB | `EF96BB` | 1.90+ |  |
| U+F5BC | `EF96BC` | 1.90+ |  |
| U+F5BD | `EF96BD` | 1.90+ |  |
| U+F5BE | `EF96BE` | 1.90+ |  |
| U+F5BF | `EF96BF` | 1.90+ |  |
| U+F5C0 | `EF9780` | 1.90+ |  |
| U+F5C1 | `EF9781` | 1.90+ |  |
| U+F5C3 | `EF9783` | 1.90+ |  |
| U+F5C4 | `EF9784` | 1.90+ |  |
| U+F5C5 | `EF9785` | 1.90+ |  |
| U+F5CE | `EF978E` | 1.90+ |  |
| U+F5CF | `EF978F` | 1.90+ |  |
| U+F5D0 | `EF9790` | 1.90+ |  |
| U+F5D8 | `EF9798` | 1.90+ |  |
| U+F5D9 | `EF9799` | 1.90+ |  |
| U+F5DB | `EF979B` | 1.90+ |  |
| U+F5DC | `EF979C` | 1.90+ |  |
| U+F5DD | `EF979D` | 1.90+ |  |
| U+F5DE | `EF979E` | 1.90+ |  |
| U+F5E0 | `EF97A0` | 1.90+ |  |
| U+F5E1 | `EF97A1` | 1.90+ |  |
| U+F5E2 | `EF97A2` | 1.90+ |  |
| U+F5E4 | `EF97A4` | 1.90+ |  |
| U+F5F4 | `EF97B4` | 1.90+ |  |
| U+F5F5 | `EF97B5` | 1.90+ |  |
| U+F5F6 | `EF97B6` | 1.90+ |  |
| U+F5F7 | `EF97B7` | 1.90+ |  |
| U+F5F8 | `EF97B8` | 1.90+ |  |
| U+F5F9 | `EF97B9` | 1.90+ |  |
| U+F5FB | `EF97BB` | 1.90+ |  |
| U+F5FC | `EF97BC` | 1.90+ |  |
| U+F5FF | `EF97BF` | 1.90+ |  |
| U+F600 | `EF9880` | 1.90+ |  |
| U+F601 | `EF9881` | 1.90+ |  |
| U+F614 | `EF9894` | 1.90+ |  |
| U+F634 | `EF98B4` | 1.90+ |  |
| U+F635 | `EF98B5` | 1.90+ |  |
| U+F636 | `EF98B6` | 1.90+ |  |
| U+F637 | `EF98B7` | 1.90+ |  |
| U+F638 | `EF98B8` | 1.90+ |  |
| U+F639 | `EF98B9` | 1.90+ |  |
| U+F63A | `EF98BA` | 1.90+ |  |
| U+F63B | `EF98BB` | 1.90+ |  |
| U+F63C | `EF98BC` | 1.90+ |  |
| U+F63D | `EF98BD` | 1.90+ |  |
| U+F63E | `EF98BE` | 1.90+ |  |
| U+F63F | `EF98BF` | 1.90+ |  |
| U+F640 | `EF9980` | 1.90+ |  |
| U+F642 | `EF9982` | 1.90+ |  |
| U+F643 | `EF9983` | 1.90+ |  |
| U+F644 | `EF9984` | 1.90+ |  |
| U+F645 | `EF9985` | 1.90+ |  |
| U+F646 | `EF9986` | 1.90+ |  |
| U+F647 | `EF9987` | 1.90+ |  |
| U+F648 | `EF9988` | 1.90+ |  |
| U+F649 | `EF9989` | 1.90+ |  |
| U+F64A | `EF998A` | 1.90+ |  |
| U+F64B | `EF998B` | 1.90+ |  |
| U+F66E | `EF99AE` | 1.90+ |  |
| U+F66F | `EF99AF` | 1.90+ |  |
| U+F670 | `EF99B0` | 1.90+ |  |
| U+F671 | `EF99B1` | 1.90+ |  |
| U+F672 | `EF99B2` | 1.90+ |  |
| U+F685 | `EF9A85` | 1.90+ |  |
| U+F698 | `EF9A98` | 1.90+ | arrow turn down |
| U+F699 | `EF9A99` | 1.90+ | arrow turn up |
| U+F69A | `EF9A9A` | 1.90+ | arrow up-left |
| U+F69B | `EF9A9B` | 1.90+ | arrow return |
| U+F69C | `EF9A9C` | 1.90+ | arrow up |
| U+F69D | `EF9A9D` | 1.90+ | arrow left |
| U+F69E | `EF9A9E` | 1.90+ | arrow down |
| U+F69F | `EF9A9F` | 1.90+ | arrow right (blue) |
| U+F6AD | `EF9AAD` | 1.90+ | refresh |
| U+F6AE | `EF9AAE` | 1.90+ | loop |
| U+F6D4 | `EF9B94` | 1.90+ |  |
| U+F6D5 | `EF9B95` | 1.90+ |  |
| U+F6D6 | `EF9B96` | 1.90+ |  |
| U+F6D7 | `EF9B97` | 1.90+ |  |
| U+F6D8 | `EF9B98` | 1.90+ |  |
| U+F6D9 | `EF9B99` | 1.90+ |  |
| U+F6DA | `EF9B9A` | 1.90+ |  |
| U+F6DB | `EF9B9B` | 1.90+ |  |
| U+F6DC | `EF9B9C` | 1.90+ |  |
| U+F6DD | `EF9B9D` | 1.90+ |  |
| U+F6DE | `EF9B9E` | 1.90+ |  |
| U+F6DF | `EF9B9F` | 1.90+ |  |

Ranges without pictures in the list are empty slots (nothing drawn).
