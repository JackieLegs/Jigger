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
  }
];