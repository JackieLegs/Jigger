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
    category: 'Long Drinks',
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
  }
];