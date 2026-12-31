'use strict';

/*
 * Jigger starter recipe library — bundled with the app so the watch has
 * drinks to show before the user imports anything.
 *
 * This file is the phone-side source of truth for the starter library.
 * config/recipes.json mirrors it for the hosted config page; the test
 * suite (tests/pack.test.js) fails if the two drift apart.
 *
 * Every recipe must satisfy src/pkjs/pack.js LIMITS (enforced by tests):
 * name <= 40 bytes, each ingredient <= 64, each step <= 140.
 */

module.exports = [
  {
    name: 'Old Fashioned',
    category: 'Classics',
    ingredients: [
      '2 oz bourbon',
      '1 sugar cube',
      '2 dashes Angostura bitters',
      '1 splash of water'
    ],
    steps: [
      'Muddle the sugar with the bitters and water until mostly dissolved.',
      'Add the bourbon and one large ice cube. Stir for 20 seconds.',
      'Strain over a large cube, or serve straight up. Garnish with orange peel.'
    ]
  },
  {
    name: 'Daiquiri',
    category: 'Classics',
    ingredients: [
      '2 oz white rum',
      '1 oz fresh lime juice',
      '0.75 oz simple syrup'
    ],
    steps: [
      'Shake everything hard with ice for 10 seconds.',
      'Double strain into a chilled coupe glass.',
      'Garnish with a lime wheel, if you like.'
    ]
  },
  {
    name: 'Margarita',
    category: 'Classics',
    ingredients: [
      '2 oz blanco tequila',
      '1 oz fresh lime juice',
      '0.5 oz orange liqueur',
      '0.25 oz agave syrup (optional)'
    ],
    steps: [
      'Rub a lime wedge over a chilled glass and dip the rim in salt.',
      'Shake all ingredients with ice for 10 seconds.',
      'Strain into the glass. Serve up, or on fresh ice.'
    ]
  },
  {
    name: 'Negroni',
    category: 'Classics',
    ingredients: [
      '1 oz gin',
      '1 oz Campari',
      '1 oz sweet vermouth'
    ],
    steps: [
      'Add gin, Campari and sweet vermouth to a mixing glass with ice.',
      'Stir for 20 to 30 seconds until well chilled.',
      'Strain over a large cube. Garnish with an orange peel.'
    ]
  },
  {
    name: 'Manhattan',
    category: 'Classics',
    ingredients: [
      '2 oz rye whiskey',
      '1 oz sweet vermouth',
      '2 dashes Angostura bitters'
    ],
    steps: [
      'Stir all ingredients with ice for 20 seconds.',
      'Strain into a chilled coupe glass.',
      'Garnish with a brandied cherry.'
    ]
  },
  {
    name: 'Moscow Mule',
    category: 'Long Drinks',
    ingredients: [
      '2 oz vodka',
      '0.5 oz fresh lime juice',
      '4 oz ginger beer',
      'Lime wedge, for garnish'
    ],
    steps: [
      'Fill a copper mug or highball with ice.',
      'Add the vodka and lime juice, then top with ginger beer.',
      'Stir gently once. Garnish with a lime wedge.'
    ]
  },
  {
    name: 'Mojito',
    category: 'Long Drinks',
    ingredients: [
      '2 oz white rum',
      '0.75 oz fresh lime juice',
      '0.5 oz simple syrup',
      '8 to 10 fresh mint leaves',
      'Soda water'
    ],
    steps: [
      'Gently muddle the mint with the simple syrup and lime juice.',
      'Fill a highball with crushed ice and add the rum.',
      'Top with soda water and stir to combine. Garnish with a mint sprig.'
    ]
  },
  {
    name: 'Whiskey Sour',
    category: 'Classics',
    ingredients: [
      '2 oz bourbon',
      '0.75 oz fresh lemon juice',
      '0.5 oz simple syrup',
      '1 dash Angostura bitters',
      '1 egg white (optional)'
    ],
    steps: [
      'If using egg white, dry shake (no ice) for 10 seconds.',
      'Shake again with ice for 10 seconds.',
      'Double strain into a chilled glass. Dot with bitters.'
    ]
  },
  {
    name: 'Cosmopolitan',
    category: 'Classics',
    ingredients: [
      '1.5 oz citron vodka',
      '1 oz orange liqueur (triple sec)',
      '0.5 oz fresh lime juice',
      '0.5 oz cranberry juice'
    ],
    steps: [
      'Shake all ingredients with ice until well chilled.',
      'Double strain into a chilled martini glass.',
      'Garnish with an orange twist.'
    ]
  },
  {
    name: 'Mai Tai',
    category: 'Tiki',
    ingredients: [
      '1 oz aged Jamaican rum',
      '1 oz white rum',
      '0.5 oz orange curacao',
      '0.5 oz orgeat syrup',
      '0.75 oz fresh lime juice'
    ],
    steps: [
      'Shake all ingredients with crushed ice until the tin frosts.',
      'Pour unstrained into the glass (it will be full).',
      'Garnish with a mint sprig and the spent lime shell.'
    ]
  },
  {
    name: "Dark 'n' Stormy",
    category: "Long Drinks",
    ingredients: [
      '2 oz dark rum',
      '4 oz ginger beer',
      'Lime wedge, for garnish'
    ],
    steps: [
      'Fill a highball with ice and add the ginger beer.',
      'Float the dark rum on top — do not stir.',
      'Garnish with a lime wedge.'
    ]
  },
  {
    name: 'Martini',
    category: 'Classics',
    ingredients: [
      '2.5 oz gin',
      '0.5 oz dry vermouth',
      '1 dash orange bitters'
    ],
    steps: [
      'Stir gin, vermouth and bitters with ice for 30 seconds.',
      'Strain into a chilled martini glass.',
      'Garnish with an olive, or a lemon twist.'
    ]
  },
  {
    name: 'Martinez',
    category: 'Classics',
    ingredients: [
      '1.5 oz London dry gin',
      '1 oz sweet vermouth',
      '0.5 oz maraschino liqueur',
      '2 dashes orange bitters'
    ],
    steps: [
      'Stir all ingredients with ice for 20 to 30 seconds.',
      'Strain into a chilled coupe glass.',
      'Garnish with a lemon twist.'
    ]
  },
  {
    name: 'Sidecar',
    category: 'Classics',
    ingredients: [
      '1.5 oz cognac',
      '0.75 oz orange liqueur (triple sec)',
      '0.75 oz fresh lemon juice',
      'Sugar rim, optional'
    ],
    steps: [
      'Rub a lemon wedge over the glass and dip the rim in sugar, if using.',
      'Shake all ingredients with ice for 10 seconds.',
      'Strain into the glass and serve up.'
    ]
  },
  {
    name: 'Sazerac',
    category: 'Classics',
    ingredients: [
      '2 oz rye whiskey',
      '0.25 oz simple syrup',
      "3 dashes Peychaud's bitters",
      '1 dash Angostura bitters',
      'Absinthe, for rinsing the glass'
    ],
    steps: [
      'Chill a glass, then rinse it with absinthe and discard the excess.',
      'Stir the whiskey, syrup and bitters with ice for 20 seconds.',
      'Strain into the prepared glass. Garnish with a lemon twist.'
    ]
  },
  {
    name: 'Aviation',
    category: 'Classics',
    ingredients: [
      '2 oz gin',
      '0.5 oz maraschino liqueur',
      '0.5 oz creme de violette',
      '0.5 oz fresh lemon juice'
    ],
    steps: [
      'Shake all ingredients with ice for 10 seconds.',
      'Double strain into a chilled coupe glass.',
      'Garnish with a cherry.'
    ]
  },
  {
    name: 'Tom Collins',
    category: 'Long Drinks',
    ingredients: [
      '2 oz gin',
      '0.75 oz fresh lemon juice',
      '0.5 oz simple syrup',
      'Soda water',
      'Lemon slice and cherry, for garnish'
    ],
    steps: [
      'Shake the gin, lemon and syrup with ice, then strain into a highball filled with ice.',
      'Top with soda water and stir gently.',
      'Garnish with a lemon slice and cherry.'
    ]
  },
  {
    name: 'Cuba Libre',
    category: 'Long Drinks',
    ingredients: [
      '2 oz white rum',
      '4 oz cola',
      '0.5 oz fresh lime juice',
      'Lime wedge, for garnish'
    ],
    steps: [
      'Fill a highball with ice and add the rum and lime juice.',
      'Top with cola and stir gently.',
      'Garnish with a lime wedge.'
    ]
  },
  {
    name: 'Aperol Spritz',
    category: 'Long Drinks',
    ingredients: [
      '1 oz Aperol',
      '1.5 oz prosecco',
      'Splash of soda water',
      'Orange slice, for garnish'
    ],
    steps: [
      'Fill a wine glass with ice.',
      'Add the prosecco, Aperol and a splash of soda.',
      'Stir gently and garnish with an orange slice.'
    ]
  },
  {
    name: 'Painkiller',
    category: 'Tiki',
    ingredients: [
      "1.5 oz dark rum (Pusser's preferred)",
      '4 oz pineapple juice',
      '1 oz orange juice',
      '1 oz cream of coconut',
      'Nutmeg, for garnish'
    ],
    steps: [
      'Shake the rum, pineapple, orange and coconut with ice for 10 seconds.',
      'Pour into a glass filled with fresh ice.',
      'Grate nutmeg generously over the top.'
    ]
  },
  {
    name: 'Zombie',
    category: 'Tiki',
    ingredients: [
      '1 oz dark Jamaican rum',
      '1 oz white rum',
      '1 oz 151-proof rum',
      '1 oz fresh lime juice',
      '0.5 oz fresh grapefruit juice',
      '0.5 oz grenadine',
      '0.5 oz cinnamon syrup',
      'Absinthe and Angostura, to spritz'
    ],
    steps: [
      'Flash-blend or shake the rums, juices, grenadine and cinnamon syrup with crushed ice.',
      'Pour into a tall glass and spritz absinthe and Angostura over the top.',
      'Garnish with mint and serve with a straw - one per sitting.'
    ]
  },
  {
    name: "Bellini",
    category: "Contemporary Classics",
    ingredients: [
      "100 ml Prosecco",
      "50 ml White Peach Puree"
    ],
    steps: [
      "Pour peach puree into the mixing glass with ice, add the Prosecco wine.",
      "Stir gently and pour in a chilled flute glass.",
      "Note: PUCCINI - Fresh Mandarin Orange Juice; ROSSINI - Fresh Strawberry Puree; TINTORETTO - Fresh Pomegranate Juice."
    ]
  },
  {
    name: "Black Russian",
    category: "Contemporary Classics",
    ingredients: [
      "50 ml Vodka",
      "20 ml Coffee Liqueur"
    ],
    steps: [
      "Pour the ingredients into the old fashioned glass filled with ice cubes.",
      "Stir gently.",
      "Note: WHITE RUSSIAN - Float fresh cream on the top and stir in slowly."
    ]
  },
  {
    name: "Bloody Mary",
    category: "Contemporary Classics",
    ingredients: [
      "45 ml Vodka",
      "90 ml Tomato Juice",
      "15 ml Fresh Lemon Juice",
      "2 dashes Worcestershire Sauce",
      "Tabasco",
      "Celery Salt",
      "Pepper (Up to taste)",
      "Garnish: Celery, Lemon Wedge (Optional)"
    ],
    steps: [
      "Stir gently all the ingredients in a mixing glass with ice, pour into rocks glass.",
      "Note: If requested served with ice, pour into highball glass."
    ]
  },
  {
    name: "Caipirinha",
    category: "Contemporary Classics",
    ingredients: [
      "60 ml Cachaça",
      "1 Lime cut into small wedges",
      "4 Teaspoons White Cane Sugar"
    ],
    steps: [
      "Place lime and sugar into a double old fashioned glass and muddle gently.",
      "Fill the glass with cracked ice and add Cachaça.",
      "Stir gently to involve ingredients.",
      "Note: CAIPIROSKA - Instead of Cachaça use Vodka;"
    ]
  },
  {
    name: "Champagne Cocktail",
    category: "Contemporary Classics",
    ingredients: [
      "90 ml Chilled Champagne",
      "10 ml Cognac",
      "2 dashes Angostura bitters",
      "Few drops of Grand Marnier (optional)",
      "1 sugar cube",
      "Garnish: Garnish with orange zest and maraschino cherry."
    ],
    steps: [
      "Place the sugar cube with 2 dashes of bitters in a large Champagne glass, add the cognac.",
      "Pour gently chilled Champagne."
    ]
  },
  {
    name: "Corpse Reviver #2",
    category: "Contemporary Classics",
    ingredients: [
      "30 ml Gin",
      "30 ml Cointreau",
      "30 ml Lillet Blanc",
      "30 ml Fresh Lemon Juice",
      "1 dash Absinthe",
      "Garnish: Garnish with orange zest"
    ],
    steps: [
      "Pour all ingredients into shaker with ice.",
      "Shake well and strain in chilled cocktail glass."
    ]
  },
  {
    name: "French 75",
    category: "Contemporary Classics",
    ingredients: [
      "30 ml Gin",
      "15 ml Fresh Lemon Juice",
      "15 ml Sugar Syrup",
      "60 ml Champagne"
    ],
    steps: [
      "Pour all the ingredients, except Champagne, into a shaker.",
      "Shake well and strain into a Champagne flute.",
      "Top up with Champagne.",
      "Stir gently."
    ]
  },
  {
    name: "French Connection",
    category: "Contemporary Classics",
    ingredients: [
      "35 ml Cognac",
      "35 ml Amaretto"
    ],
    steps: [
      "Pour all ingredients directly into an old fashioned glass filled with ice cubes.",
      "Stir gently."
    ]
  },
  {
    name: "Golden Dream",
    category: "Contemporary Classics",
    ingredients: [
      "20 ml Galliano",
      "20 ml Triple Sec",
      "20 ml Fresh Orange Juice",
      "10 ml Fresh Cream"
    ],
    steps: [
      "Pour all ingredients into shaker filled with ice.",
      "Shake briskly for few seconds.",
      "Strain into chilled cocktail glass."
    ]
  },
  {
    name: "Grasshopper",
    category: "Contemporary Classics",
    ingredients: [
      "20 ml Crème de Cacao (White)",
      "20 ml Crème de Menthe (Green)",
      "20 ml Fresh Cream",
      "Garnish: N/A, optional mint leaf"
    ],
    steps: [
      "Pour all ingredients into shaker filled with ice.",
      "Shake briskly for few seconds.",
      "Strain into chilled cocktail glass."
    ]
  },
  {
    name: "Hemingway Special",
    category: "Contemporary Classics",
    ingredients: [
      "60 ml Rum",
      "40 ml Grapefruit Juice",
      "15 ml Maraschino Luxardo",
      "15 ml Fresh Lime"
    ],
    steps: [
      "Pour all ingredients into a shaker with ice.",
      "Shake well and strain into a large cocktail glass."
    ]
  },
  {
    name: "Horse's Neck",
    category: "Contemporary Classics",
    ingredients: [
      "40 ml Cognac",
      "120 ml Ginger Ale",
      "Dash of Angostura Bitters (optional)",
      "Garnish: Garnish with a rind of one lemon spiral."
    ],
    steps: [
      "Pour Cognac and ginger ale directly into a highball glass with ice cubes.",
      "Stir gently.",
      "If preferred, add dashes of Angostura Bitter."
    ]
  },
  {
    name: "Irish Coffee",
    category: "Contemporary Classics",
    ingredients: [
      "50 ml Irish Whiskey",
      "120 ml Hot coffee",
      "50 ml Fresh cream (Chilled)",
      "1 teaspoon Sugar"
    ],
    steps: [
      "Warm black coffee is poured into a pre-heated Irish coffee glass.",
      "Whiskey and at least one teaspoon of sugar is added and stirred until dissolved.",
      "Fresh thick chilled cream is carefully poured over the back of a spoon held just above the surface of the coffee.",
      "The layer of cream will float on the coffee without mixing.",
      "Plain sugar can be replaced with sugar syrup"
    ]
  },
  {
    name: "KIR",
    category: "Contemporary Classics",
    ingredients: [
      "90 ml Dry White Wine",
      "10 ml Crème de Cassis"
    ],
    steps: [
      "Pour Crème de Cassis into glass, top up with white wine.",
      "Note: KIR ROYAL - Use Champagne instead of white wine"
    ]
  },
  {
    name: "Long Island Ice Tea",
    category: "Contemporary Classics",
    ingredients: [
      "15 ml Vodka",
      "15 ml Tequila",
      "15 ml White rum",
      "15 ml Gin",
      "15 ml Cointreau",
      "30 ml Lemon juice",
      "20 ml Simple syrup",
      "Top with Cola",
      "Garnish: Lemon Slice (Optional)"
    ],
    steps: [
      "Add all ingredients into a highball glass filled with ice.",
      "Stir gently."
    ]
  },
  {
    name: "Mai-Tai",
    category: "Contemporary Classics",
    ingredients: [
      "30 ml Amber Jamaican Rum",
      "30 ml Martinique Molasses Rhum",
      "15 ml Orange Curacao",
      "15 ml Orgeat Syrup (Almond)",
      "30 ml Fresh Lime Juice",
      "7.5 ml Simple Syrup",
      "Garnish: Garnish with pineapple spear, mint leaves, and lime"
    ],
    steps: [
      "Add all ingredients into a shaker with ice.",
      "Shake and pour into a double rocks glass or a highball glass.",
      "The Martinique molasses rum used by Trader Vic was not an Agricole rum but a type of “rummy” from molasses."
    ]
  },
  {
    name: "Mimosa",
    category: "Contemporary Classics",
    ingredients: [
      "75 ml Fresh orange juice",
      "75 ml Prosecco",
      "Garnish: Garnish with an orange twist (optional)."
    ],
    steps: [
      "Pour orange juice into a flute glass and gently pour the sparkling wine.",
      "Stir gently.",
      "Note: Also known as Buck's Fizz."
    ]
  },
  {
    name: "Mint Julep",
    category: "Contemporary Classics",
    ingredients: [
      "60 ml Bourbon Whiskey",
      "4 fresh Mint sprigs",
      "1 tsp Powdered Sugar",
      "2 tsp Water",
      "Garnish: Garnish with a mint sprig."
    ],
    steps: [
      "In Julep Stainless Steel Cup gently muddle the mint with sugar and water.",
      "Fill the glass with cracked ice, add the Bourbon and stir well until the cup frosts."
    ]
  },
  {
    name: "Pina Colada",
    category: "Contemporary Classics",
    ingredients: [
      "50 ml White Rum",
      "30 ml Coconut Cream",
      "50 ml Fresh Pineapple Juice",
      "Garnish: Garnish with a slice of pineapple with a cocktail"
    ],
    steps: [
      "Blend all the ingredients with ice in an electric blender, pour into a large glass, and serve with straws.",
      "Note: Historically a few drops of fresh lime juice were added to taste.",
      "4 slices of fresh pineapple can be used instead of juice"
    ]
  },
  {
    name: "Pisco Sour",
    category: "Contemporary Classics",
    ingredients: [
      "60 ml Pisco",
      "30 ml Fresh Lemon Juice",
      "20 ml Simple Syrup",
      "1 Raw Egg White",
      "Garnish: Few dashes of Amargo bitters on top as an aromatic"
    ],
    steps: [
      "Add all ingredients into a shaker with ice.",
      "Shake and strain into a chilled goblet glass."
    ]
  },
  {
    name: "Sea Breeze",
    category: "Contemporary Classics",
    ingredients: [
      "40 ml Vodka",
      "120 ml Cranberry Juice",
      "30 ml Grapefruit Juice",
      "Garnish: Garnish with orange zest and cherry"
    ],
    steps: [
      "Build all ingredients in a highball glass filled with ice."
    ]
  },
  {
    name: "Sex on the Beach",
    category: "Contemporary Classics",
    ingredients: [
      "40 ml Vodka",
      "20 ml Peach Schnapps",
      "40 ml Fresh Orange Juice",
      "40 ml Cranberry Juice",
      "Garnish: Garnish with a half orange slice."
    ],
    steps: [
      "Build all ingredients in a highball glass filled with ice."
    ]
  },
  {
    name: "Singapore Sling",
    category: "Contemporary Classics",
    ingredients: [
      "30 ml Gin",
      "15 ml Cherry liqueur",
      "7.5 ml Cointreau",
      "7.5 ml DOM Bénédictine",
      "120 ml Fresh Pineapple Juice",
      "15 ml Fresh Lime Juice",
      "10 ml Grenadine Syrup",
      "A dash of Angostura bitters",
      "Garnish: Garnish with pineapple and maraschino cherry"
    ],
    steps: [
      "Pour all ingredients into a cocktail shaker filled with ice cubes.",
      "Shake well.",
      "Strain into Hurricane glass."
    ]
  },
  {
    name: "Tequila Sunrise",
    category: "Contemporary Classics",
    ingredients: [
      "45 ml Tequila",
      "90 ml Fresh Orange Juice",
      "15 ml Grenadine Syrup",
      "Garnish: Garnish with half orange slice or an orange zest"
    ],
    steps: [
      "Pour tequila and orange juice directly into highball glass filled with ice cubes.",
      "Add the grenadine syrup to create chromatic effect (sunrise), do not stir."
    ]
  },
  {
    name: "Vesper",
    category: "Contemporary Classics",
    ingredients: [
      "45 ml Gin",
      "15 ml Vodka",
      "7.5 ml Lillet Blanc",
      "Garnish: Lemon zest"
    ],
    steps: [
      "Pour all ingredients into a cocktail shaker filled with ice cubes.",
      "Shake and strain into a chilled cocktail glass."
    ]
  },
  {
    name: "Barracuda",
    category: "New Era Drinks",
    ingredients: [
      "45 ml Gold Rum",
      "15 ml Galliano",
      "60 ml Fresh Pineapple Juice",
      "1 dash Fresh Lime Juice",
      "Top up with Prosecco",
      "Garnish: Pineapple and Cherry, optional mint sprig for"
    ],
    steps: [
      "Pour all ingredients into cocktail shaker except the Prosecco, shake well with ice, strain into chilled highball glass filled with ice and",
      "top up with Prosecco."
    ]
  },
  {
    name: "Bee's Knees",
    category: "New Era Drinks",
    ingredients: [
      "52.5 ml Dry Gin",
      "2 teaspoons Honey Syrup",
      "22.5 ml Fresh Lemon Juice",
      "22.5 ml Fresh Orange Juice",
      "Garnish: Optionally garnish with a lemon or orange zest."
    ],
    steps: [
      "Stir honey with lemon and orange juices until it dissolves, add gin and shake with ice.",
      "Strain into a chilled cocktail glass."
    ]
  },
  {
    name: "Bramble",
    category: "New Era Drinks",
    ingredients: [
      "50 ml Gin",
      "25 ml Fresh Lemon Juice",
      "12.5 ml Sugar Syrup",
      "15 ml Crème de Mûre",
      "Garnish: Garnish optionally with a lemon slice and blackberries."
    ],
    steps: [
      "Pour all ingredients into a cocktail shaker except the Crème de Mûre, shake well with ice, strain into chilled old fashioned glass filled",
      "with crushed ice, then pour the blackberry liqueur (Crème de Mûre) over the top of the drink, in a circular motion."
    ]
  },
  {
    name: "Canchanchara",
    category: "New Era Drinks",
    ingredients: [
      "60 ml Cuban Aguardiente",
      "15 ml Fresh Lime Juice",
      "15 ml Raw Honey",
      "50 ml Water",
      "Garnish: Lime wedge."
    ],
    steps: [
      "Mix honey with water and lime juice and spread the mixture on the bottom and sides of the glass.",
      "Add cracked ice, and then the rum.",
      "End by energetically stirring from bottom to top."
    ]
  },
  {
    name: "Dark ‘n' stormy",
    category: "New Era Drinks",
    ingredients: [
      "60 ml Goslings Rum",
      "100 ml Ginger Beer",
      "Garnish: Garnish with a lime wedge or slice."
    ],
    steps: [
      "In a highball glass filled with ice pour the ginger beer and top floating with the Rum."
    ]
  },
  {
    name: "Espresso Martini",
    category: "New Era Drinks",
    ingredients: [
      "50 ml Vodka",
      "30 ml Kahlúa",
      "10 ml Sugar Syrup",
      "1 strong Espresso"
    ],
    steps: [
      "Pour all ingredients into cocktail shaker, shake well with ice, strain into chilled cocktail glass."
    ]
  },
  {
    name: "Fernandito",
    category: "New Era Drinks",
    ingredients: [
      "50 ml Fernet Branca",
      "Fill up with Cola"
    ],
    steps: [
      "Pour the Fernet Branca into a double old fashioned glass with ice, fill the glass up with Cola.",
      "Gently stir."
    ]
  },
  {
    name: "French Martini",
    category: "New Era Drinks",
    ingredients: [
      "45 ml Vodka",
      "15 ml Raspberry Liqueur",
      "15 ml Fresh Pineapple Juice",
      "Garnish: Squeeze oil from lemon peel onto the drink."
    ],
    steps: [
      "Pour all ingredients into cocktail shaker, shake well with ice, strain into chilled cocktail glass."
    ]
  },
  {
    name: "Illegal",
    category: "New Era Drinks",
    ingredients: [
      "30 ml Espadin Mezcal",
      "15 ml Jamaica Overproof White Rum",
      "15 ml Falernum",
      "1 Bar Spoon Maraschino Luxardo",
      "22.5 ml Fresh Lime Juice",
      "15 ml Simple Syrup",
      "Few Drops of Egg White (Optional)"
    ],
    steps: [
      "Pour all ingredients into the shaker.",
      "Shake vigorously with ice.",
      "Strain into a chilled cocktail glass, or “on the rocks” in a traditional clay or terracotta mug."
    ]
  },
  {
    name: "Lemon drop Martini",
    category: "New Era Drinks",
    ingredients: [
      "30 ml Vodka Citron",
      "20 ml Triple Sec",
      "15 ml Fresh Lemon Juice",
      "Garnish: Garnish with sugar rim around the glass."
    ],
    steps: [
      "Pour all ingredients into cocktail shaker, shake well with ice, strain into chilled cocktail glass."
    ]
  },
  {
    name: "Naked and Famous",
    category: "New Era Drinks",
    ingredients: [
      "22.5 ml Mezcal",
      "22.5 ml Yellow Chartreuse",
      "22.5 ml Aperol",
      "22.5 ml Fresh Lime Juice"
    ],
    steps: [
      "Pour all ingredients into cocktail shaker, shake well with ice, strain into chilled cocktail glass."
    ]
  },
  {
    name: "New York Sour",
    category: "New Era Drinks",
    ingredients: [
      "60 ml Rye Whiskey or Bourbon",
      "22.5 ml Simple syrup",
      "30 ml Fresh lemon juice",
      "Few Drops of Egg White",
      "15 ml Red wine (Shiraz or Malbech)",
      "Garnish: Garnish with lemon or orange zest with cherry."
    ],
    steps: [
      "Pour all ingredients into the shaker.",
      "Shake vigorously with ice.",
      "Strain into a chilled rocks glass filled with ice.",
      "Float the wine on top."
    ]
  },
  {
    name: "Old Cuban",
    category: "New Era Drinks",
    ingredients: [
      "6/8 pcs Mint Leaves",
      "45 ml Aged Rum",
      "22.5 ml Fresh Lime Juice",
      "30 ml Simple Syrup",
      "2 Dashes Angostura Bitters",
      "60 ml Brut Champagne or Prosecco",
      "Garnish: Garnish with mint springs."
    ],
    steps: [
      "Pour all ingredients into cocktail shaker except the wine, shake well with ice, strain into chilled elegant cocktail glass.",
      "Top up with the sparkling wine."
    ]
  },
  {
    name: "Paloma",
    category: "New Era Drinks",
    ingredients: [
      "50 ml 100% Agave Tequila",
      "5 ml Fresh lime",
      "A pinch of Salt",
      "100 ml Pink Grapefruit Soda",
      "Garnish: Garnish with a slice of lime."
    ],
    steps: [
      "Poor the tequila into a highball glass, squeeze the lime juice.",
      "Add ice and salt, fill up pink grapefruit soda.",
      "Stir gently."
    ]
  },
  {
    name: "Paper Plane",
    category: "New Era Drinks",
    ingredients: [
      "30 ml Bourbon Whiskey",
      "30 ml Amaro Nonino",
      "30 ml Aperol",
      "30 ml Fresh Lemon Juice"
    ],
    steps: [
      "Pour all ingredients into cocktail shaker, shake well with ice, strain into chilled cocktail glass."
    ]
  },
  {
    name: "Penicillin",
    category: "New Era Drinks",
    ingredients: [
      "60 ml Blended Scotch Whisky",
      "7.5 ml Lagavulin 16 y Whisky",
      "22.5 ml Fresh Lemon Juice",
      "22.5 ml Honey Syrup",
      "2-3 quarter size Sliced Fresh Ginger",
      "Garnish: Garnish with candied ginger."
    ],
    steps: [
      "Muddle fresh ginger in a shaker and add the remaining ingredients, except for the Islay single malt whiskey.",
      "Fill the shaker with ice and shake.",
      "Double-strain into a chilled old fashioned glass with ice.",
      "Float the single malt whisky on top."
    ]
  },
  {
    name: "Russian Spring Punch",
    category: "New Era Drinks",
    ingredients: [
      "25 ml Vodka",
      "25 ml Fresh Lemon Juice",
      "15 ml Crème de Cassis",
      "10 ml Sugar syrup",
      "Top up Sparkling wine",
      "Garnish: Garnish with blackberries and optionally a lemon slice"
    ],
    steps: [
      "Pour all ingredients into a cocktail shaker except the sparkling wine, shake well with ice, strain into a chilled tall tumbler glass filled",
      "with ice, and top up with sparkling wine."
    ]
  },
  {
    name: "Southside",
    category: "New Era Drinks",
    ingredients: [
      "60 ml London Dry Gin",
      "30 ml Fresh Lemon Juice",
      "15 ml Simple Syrup",
      "5/6 Mint Leaves",
      "Few Drops of Egg White (Optional)",
      "Garnish: Garnish with mint springs."
    ],
    steps: [
      "Pour all ingredients into a cocktail shaker, shake well with ice, double-strain into chilled cocktail glass.",
      "Note: If egg white is used shake vigorously."
    ]
  },
  {
    name: "Spicy Fifty",
    category: "New Era Drinks",
    ingredients: [
      "50 ml Vodka Vanilla",
      "15 ml Elderflower Cordial",
      "15 ml Fresh Lime Juice",
      "10 ml Monin Honey Syrup",
      "2 thin Slices Red Chili Pepper",
      "Garnish: Garnish with a red chili pepper"
    ],
    steps: [
      "Pour all ingredients into a cocktail shaker, shake well with ice, double-strain into chilled cocktail glass."
    ]
  },
  {
    name: "Spritz",
    category: "New Era Drinks",
    ingredients: [
      "90 ml Prosecco",
      "60 ml Aperol",
      "Splash of Soda water",
      "Garnish: Garnish with a slice of orange."
    ],
    steps: [
      "Build all ingredients into a wine glass filled with ice.",
      "Stir gently.",
      "NOTE: There are other versions of the Spritz that use Campari, Cynar or Select instead of Aperol."
    ]
  },
  {
    name: "Suffering Bastard",
    category: "New Era Drinks",
    ingredients: [
      "30 ml Cognac or Brandy",
      "30 ml Gin",
      "15 ml Fresh Lime Juice",
      "2 Dashes Angostura Bitters",
      "Top up Ginger beer",
      "Garnish: Garnish with mint springs and optionally an orange"
    ],
    steps: [
      "Pour all ingredients into a cocktail shaker except the ginger beer, shake well with ice, Pour unstrained into a Collins glass or in the",
      "original S.",
      "Bastard mug and top up with ginger beer."
    ]
  },
  {
    name: "Tipperary",
    category: "New Era Drinks",
    ingredients: [
      "50 ml Irish Whiskey",
      "25 ml Sweet Red Vermouth",
      "15 ml Green Chartreuse",
      "2 Dashes Angostura Bitters",
      "Garnish: Garnish with a slice of orange."
    ],
    steps: [
      "Pour all ingredients into mixing glass with ice cubes.",
      "Stir well.",
      "Strain into chilled martini cocktail glass."
    ]
  },
  {
    name: "Tommy's Margarita",
    category: "New Era Drinks",
    ingredients: [
      "60 ml Tequila Agave 100% Reposado",
      "30 ml Fresh Lime Juice (Persiano)",
      "30 ml Agave Syrup (1/2 Water + 1/2 Agave Nectar)",
      "Garnish: Garnish with a lime slice."
    ],
    steps: [
      "Pour all ingredients into a cocktail shaker, shake well with ice, strain into a chilled rocks glass filled with ice."
    ]
  },
  {
    name: "Trinidad Sour",
    category: "New Era Drinks",
    ingredients: [
      "45 ml Angostura Bitters",
      "30 ml Orgeat Syrup",
      "22.5 ml Fresh Lemon Juice",
      "15 ml Rye Whisky"
    ],
    steps: [
      "Pour all ingredients into a cocktail shaker, shake well with ice, strain into a chilled cocktail glass."
    ]
  },
  {
    name: "VE.N.TO",
    category: "New Era Drinks",
    ingredients: [
      "45 ml White Smooth Grappa",
      "22.5 ml Fresh lemon Juice",
      "15 ml Honey mix (replace water with chamomile)",
      "15 ml Chamomile cordial",
      "10 ml Egg White (Optional)",
      "Garnish: Garnish with lemon zest and white grapes."
    ],
    steps: [
      "Pour all ingredients into the shaker.",
      "Shake vigorously with ice.",
      "Strain into a chilled small tumbler glass filled with ice.",
      "Notes: If desired water can be replaced by chamomile infusion in the honey mix."
    ]
  },
  {
    name: "Yellow Bird",
    category: "New Era Drinks",
    ingredients: [
      "30 ml White rum",
      "15 ml Galliano",
      "15 ml Triple Sec",
      "15 ml Fresh Lime Juice"
    ],
    steps: [
      "Pour all ingredients into a cocktail shaker, shake well with ice, strain into chilled cocktail glass."
    ]
  },
  {
    name: "Alexander",
    category: "The Unforgettables",
    ingredients: [
      "30 ml Cognac",
      "30 ml Crème de Cacao (Brown)",
      "30 ml Fresh Cream",
      "Garnish: Sprinkle fresh ground nutmeg on top."
    ],
    steps: [
      "Pour all ingredients into cocktail shaker filled with ice cubes.",
      "Shake and strain into a chilled cocktail glass."
    ]
  },
  {
    name: "Americano",
    category: "The Unforgettables",
    ingredients: [
      "30 ml Bitter Campari",
      "30 ml Sweet Red Vermouth",
      "A splash of Soda Water",
      "Garnish: Garnish with half orange slice and a lemon zest."
    ],
    steps: [
      "Mix the ingredients directly in an old fashioned glass filled with ice cubes.",
      "Add a splash of Soda Water.",
      "Stir gently."
    ]
  },
  {
    name: "Angel Face",
    category: "The Unforgettables",
    ingredients: [
      "30 ml Gin",
      "30 ml Apricot Brandy",
      "30 ml Calvados"
    ],
    steps: [
      "Pour all ingredients into cocktail shaker filled with ice cubes.",
      "Shake and strain into a chilled cocktail glass."
    ]
  },
  {
    name: "Between the Sheets",
    category: "The Unforgettables",
    ingredients: [
      "30 ml White Rum",
      "30 ml Cognac",
      "30 ml Triple Sec",
      "20 ml Fresh Lemon Juice"
    ],
    steps: [
      "Add all ingredients into a cocktail shaker.",
      "Shake with ice and strain into a chilled cocktail glass."
    ]
  },
  {
    name: "Boulevardier",
    category: "The Unforgettables",
    ingredients: [
      "45 ml Bourbon or Rye Whiskey",
      "30 ml Bitter Campari",
      "30 ml Sweet Red Vermouth",
      "Garnish: Garnish with orange zest, optionally a lemon zest."
    ],
    steps: [
      "Pour all ingredients into mixing glass with ice cubes.",
      "Stir well.",
      "Strain into a chilled cocktail glass."
    ]
  },
  {
    name: "Brandy Crusta",
    category: "The Unforgettables",
    ingredients: [
      "52.5 ml Brandy",
      "7.5 ml Maraschino Luxardo",
      "1 Bar Spoon Curacao",
      "15 ml Fresh Lemon Juice",
      "1 Bar Spoon Simple Syrup",
      "2 Dashes Aromatic Bitters",
      "Garnish: Rub a slice of orange (or lemon) around the rim of the"
    ],
    steps: [
      "Mix together all ingredients with ice cubes in a mixing glass and strain into prepared slim cocktail glass."
    ]
  },
  {
    name: "Casino",
    category: "The Unforgettables",
    ingredients: [
      "40 ml Old Tom Gin",
      "10 ml Maraschino Luxardo",
      "10 ml Fresh Lemon Juice",
      "2 Dashes Orange Bitters",
      "Garnish: Garnish with lemon zest and a maraschino cherry."
    ],
    steps: [
      "Pour all ingredients into cocktails shaker, shake well with ice, strain into chilled rocks glass with ice."
    ]
  },
  {
    name: "Clover Club",
    category: "The Unforgettables",
    ingredients: [
      "45 ml Gin",
      "15 ml Raspberry Syrup",
      "15 ml Fresh Lemon Juice",
      "Few Drops of Egg White",
      "Garnish: Fresh raspberries."
    ],
    steps: [
      "Pour all ingredients into cocktails shaker, shake well with ice, strain into chilled cocktail glass."
    ]
  },
  {
    name: "Dry Martini",
    category: "The Unforgettables",
    ingredients: [
      "60 ml Gin",
      "10 ml Dry Vermouth",
      "Garnish: Squeeze oil from lemon peel onto the drink, or garnish"
    ],
    steps: [
      "Pour all ingredients into mixing glass with ice cubes.",
      "Stir well.",
      "Strain into chilled martini cocktail glass."
    ]
  },
  {
    name: "Gin Fizz",
    category: "The Unforgettables",
    ingredients: [
      "45 ml Gin",
      "30 ml Fresh Lemon Juice",
      "10 ml Simple Syrup",
      "Splash of Soda Water",
      "Garnish: Garnish with a lemon slice, optional lemon zest."
    ],
    steps: [
      "Shake all ingredients with ice except soda water.",
      "Pour into thin tall Tumbler glass , top with a splash soda water.",
      "NOTE: Serve without ice."
    ]
  },
  {
    name: "Hanky Panky",
    category: "The Unforgettables",
    ingredients: [
      "45 ml London Dry Gin",
      "45 ml Sweet Red Vermouth",
      "7.5 ml Fernet Branca",
      "Garnish: Orange zest."
    ],
    steps: [
      "Pour all ingredients into mixing glass with ice cubes.",
      "Stir well.",
      "Strain into chilled cocktail glass."
    ]
  },
  {
    name: "John Collins",
    category: "The Unforgettables",
    ingredients: [
      "45 ml Gin",
      "30 ml Fresh Lemon Juice",
      "15 ml Simple Syrup",
      "60 ml Soda Water",
      "Garnish: Garnish with a lemon slice and maraschino cherry."
    ],
    steps: [
      "Pour all ingredients directly into a highball filled with ice.",
      "Stir gently.",
      "NOTE: Use ‘Old Tom' Gin for Tom Collins."
    ]
  },
  {
    name: "Last word",
    category: "The Unforgettables",
    ingredients: [
      "22.5 ml Gin",
      "22.5 ml Green Chartreuse",
      "22.5 ml Maraschino Luxardo",
      "22.5 ml Fresh Lime Juice"
    ],
    steps: [
      "Add all ingredients into a cocktail shaker.",
      "Shake with ice and strain into a chilled cocktail glass."
    ]
  },
  {
    name: "Mary Pickford",
    category: "The Unforgettables",
    ingredients: [
      "45 ml White Rum",
      "45 ml Fresh Pineapple Juice",
      "7.5 ml Maraschino Luxardo",
      "5 ml Grenadine Syrup"
    ],
    steps: [
      "Pour all ingredients into a cocktail shaker, shake well with ice, strain into a chilled cocktail glass."
    ]
  },
  {
    name: "Monkey Gland",
    category: "The Unforgettables",
    ingredients: [
      "45 ml Dry Gin",
      "45 ml Fresh Orange Juice",
      "1 Table Spoon Absinthe",
      "1 Table Spoon Grenadine Syrup"
    ],
    steps: [
      "Pour all ingredients into a cocktail shaker, shake well with ice, strain into a chilled cocktail glass."
    ]
  },
  {
    name: "Paradise",
    category: "The Unforgettables",
    ingredients: [
      "30 ml Gin",
      "20 ml Apricot Brandy",
      "15 ml Fresh Orange Juice"
    ],
    steps: [
      "Pour all ingredients into cocktail shaker, shake well with ice, strain into chilled cocktail glass."
    ]
  },
  {
    name: "Planter's Punch",
    category: "The Unforgettables",
    ingredients: [
      "45 ml Jamaican Rum",
      "15 ml Lime Juice",
      "30 ml Sugar Cane Juice",
      "Garnish: Garnish with orange zest."
    ],
    steps: [
      "Pour all ingredients directly in a small tumbler or a typical terracotta glass.",
      "NOTE: Add dilution up to taste, it can be given by water, ice or fresh juices."
    ]
  },
  {
    name: "Porto Flip",
    category: "The Unforgettables",
    ingredients: [
      "15 ml Brandy",
      "45 ml Red Tawny Port Wine",
      "10 ml Egg Yolk",
      "Garnish: Sprinkle with fresh ground nutmeg."
    ],
    steps: [
      "Pour all ingredients into a cocktail shaker, shake well with ice, strain into a chilled cocktail glass."
    ]
  },
  {
    name: "Ramos Fizz",
    category: "The Unforgettables",
    ingredients: [
      "45 ml Gin",
      "15 ml Fresh Lime Juice",
      "15 ml Fresh Lemon Juice",
      "30 ml Sugar Syrup",
      "60 ml Cream",
      "30 ml Egg white",
      "3 Dashes Orange Flower Water",
      "2 Drops Vanilla Extract",
      "Soda Water"
    ],
    steps: [
      "Pour all ingredients except soda water in a cocktail shaker with ice, Shake for two minutes, double strain in a glass, pour the drink back",
      "in the shaker, and hard shake without ice for one minute.",
      "Strain into a highball glass, top up with soda.",
      "NOTE: The drink was invented by Henry Ramos in 1888, at his bar Meyer's Table d'Hôtel Internationale in New Orleans.",
      "The Ramos Fizz was originally shaken for 12 minutes by a crew of 30 bartenders who passed the shaker from one to another."
    ]
  },
  {
    name: "Rusty Nail",
    category: "The Unforgettables",
    ingredients: [
      "45 ml Scotch Whisky",
      "25 ml Drambuie",
      "Garnish: Garnish with lemon zest."
    ],
    steps: [
      "Pour all ingredients directly into an old fashioned glass filled with ice.",
      "Stir gently."
    ]
  },
  {
    name: "Stinger",
    category: "The Unforgettables",
    ingredients: [
      "50 ml Cognac",
      "20 ml White Crème de Menthe",
      "Garnish: Optional mint leave."
    ],
    steps: [
      "Pour all ingredients into mixing glass with ice cubes.",
      "Stir well.",
      "Strain into chilled martini cocktail glass."
    ]
  },
  {
    name: "Tuxedo",
    category: "The Unforgettables",
    ingredients: [
      "30 ml Old Tom Gin",
      "30 ml Dry Vermouth",
      "1/2 Bar Spoon Maraschino Luxardo",
      "1/4 Bar Spoon of Absinthe",
      "3 Dashes Orange Bitters",
      "Garnish: Garnish with cherry and lemon zest"
    ],
    steps: [
      "Pour all ingredients into mixing glass with ice cubes.",
      "Stir well.",
      "Strain into chilled martini cocktail glass."
    ]
  },
  {
    name: "Vieux Carrè",
    category: "The Unforgettables",
    ingredients: [
      "30 ml Rye Whiskey",
      "30 ml Cognac",
      "30 ml Sweet Vermouth",
      "1 Bar Spoon Bénédictine",
      "2 Dashes Peychaud's Bitters",
      "Garnish: Garnish with orange zest and maraschino cherry."
    ],
    steps: [
      "Pour all ingredients into mixing glass with ice cubes.",
      "Stir well.",
      "Strain into a chilled cocktail glass."
    ]
  },
  {
    name: "White Lady",
    category: "The Unforgettables",
    ingredients: [
      "40 ml Gin",
      "30 ml Triple Sec",
      "20 ml Fresh Lemon Juice"
    ],
    steps: [
      "Pour all ingredients into a cocktail shaker, shake well with ice, strain into a chilled cocktail glass."
    ]
  },];
