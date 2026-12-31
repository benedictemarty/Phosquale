# ADR 0003 : SQLDOS, DOS libre, compatible FLEX

Nommé SQDOS jusqu'à la version 0.39.0 ; renommé le 2026-12-31, à la demande de l'utilisateur.

- **Statut** : accepté, 2026-12-28
- **Contexte** : le Squale emploie FLEX 9. Ses sources ne sont pas publiées sous une licence libre. Le FLEX User Group rapporte sur son site (page « Copyright Clearances », lue le 2026-12-28) que Dave Shirk,
  présenté comme détenteur des droits de TSC, permet d'en disposer librement s'il est prévenu ou reçoit une copie : c'est une permission rapportée, pas une licence. Un système sous EUPL lève le doute et peut être modifié.
- **Décision** : écrire un système de disquettes sous EUPL-1.2, avec le même format de disquette, les mêmes appels et les mêmes adresses, pour que les programmes d'époque marchent.
  Il se charge depuis une disquette, comme FLEX, et non depuis la ROM : les programmes attendent ses services en RAM, de $C000 à $DFFF.
- **Méthode** : celle de l'ADR 0002. La description (`dos/SPEC.md`) vient des manuels publics de 1979 et de l'observation d'une disquette : organisation des secteurs, adresses appelées par les
  programmes. Le système est écrit dans un dossier isolé, sans FLEX ni ses commandes, et ses essais emploient des disquettes fabriquées pour cela.
- **Étapes** : 1 lire (démarrer, catalogue, montrer un fichier, lancer un programme) ; 2 écrire (copier, effacer, renommer, formater) ; 3 logiciels d'époque, un par un, sur des copies.
- **Conséquences** : FLEX lui-même reste nécessaire pour ce qui n'est pas encore écrit. Ceci décrit une méthode, pas un avis juridique.
