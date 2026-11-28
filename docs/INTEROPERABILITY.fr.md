# Interoperabilite et limites de publication

Ce projet cree un programme de synthese independant qui interagit avec le DSP,
la facade et les interfaces d'une pedale PitchFactor. Il ne reproduit pas les
algorithmes d'effets Eventide et n'est ni approuve ni distribue par Eventide.
Le nom du produit sert uniquement a identifier la compatibilite.

## Cadre europeen

Reference officielle :
[directive 2009/24/CE sur la protection juridique des programmes d'ordinateur](https://eur-lex.europa.eu/legal-content/FR/TXT/?uri=CELEX:32009L0024).

- **Article 5(3)** : la personne ayant le droit d'utiliser une copie peut, dans
  le cadre des actes qu'elle est autorisee a effectuer, observer, etudier ou
  tester le fonctionnement pour determiner les idees et principes sous-jacents.
- **Article 6(1)** : l'exception de decompilation pour interoperabilite est
  conditionnelle. Les actes doivent etre indispensables, realises par une
  personne habilitee, les informations ne doivent pas etre deja facilement
  accessibles et les parties etudiees doivent etre limitees au necessaire.
- **Article 6(2)-(3)** : les informations ne peuvent pas servir a d'autres
  objectifs, etre communiquees au-dela de ce qui est necessaire a
  l'interoperabilite, ni produire un programme substantiellement similaire
  dans son expression ou un autre acte portant atteinte aux droits.

Ce n'est pas une autorisation generale de copier ou redistribuer un firmware,
de diffuser des cles, ou de contourner toute protection. Les conditions de
l'exception, la transposition nationale et les autres obligations doivent etre
examinees pour chaque usage. Cette notice n'est **pas un avis juridique** et ne
garantit pas automatiquement la liceite de toute modification ou publication.

## Methode et contenu public

La documentation expose des informations fonctionnelles d'interoperabilite :
format du conteneur, organisation des espaces memoire, adresses des interfaces
residentes utilisees, protocole de facade, hypotheses d'horloge et contraintes
du compilateur. Les moteurs et routines publies sont notre code independant
ou des adaptations de composants ouverts dont les licences sont conservees.
Les glyphes 3 x 5 de l'UI sont les notres, pas une police extraite du constructeur.

Le build lit la copie officielle fournie localement, valide son empreinte et
ses tables de chargement, puis reutilise les pilotes residents uniquement dans
les fichiers generes sur la machine de l'utilisateur. Aucun de ces blocs n'est
inclus dans les sources distribuees. Cette reutilisation locale ne constitue
pas une licence de redistribution du firmware resultant.

Sont exclus des commits et de l'historique public :

- images officielles ou CFW contenant leurs composants, code resident extrait,
  desassemblages/decompilations et dumps de Flash ;
- outils/SDK proprietaires, installateurs et logiciels de mise a jour ;
- manuels, captures/elements graphiques du constructeur, sauvegardes de presets,
  captures materielles privees, numeros de serie et donnees de calibration.

Le kit ne fournit pas de cles, de bypass de protection ou de clonage des effets
Eventide. La licence MIT porte sur notre code, pas sur les composants proprietaires
que l'utilisateur peut fournir au build. Ne pas publier les BAM generes ni ajouter
automatiquement les artefacts d'un build a une release ou une action GitHub.
