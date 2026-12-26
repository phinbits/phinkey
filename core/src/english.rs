//! Common English words that spelling rules can't bring back after Telex changed them: they give a
//! possible Vietnamese syllable (`test` is `tét`) or lose a doubled letter (`office`).
//!
//! Words are left out when people do type them for a common Vietnamese word, as `car` for `cả`.

pub const WORDS: &str = "
    affair affect afford air arm arts ask asks asses assess asset assets assign assist assume
    away axis bass beets berm berry best bets bins bits boar boast boats books boom boost boots
    bore bores born boss bosses bots box boxer boxes brown buffer burn burns bus buses bust busy
    carry chairs charm charms chars chasm cheese cherry chips chose chosen churn class classes
    cliff clips close coast coats coax coffee cons cooks cops core cores corn corps cors cost
    costs cross cuff curry dawn days deer def dense desk differ difference different difficult
    dips disk disks docs does donor door doors dos dose doses dots down drama draw drawn dress
    drips dusk dust effect effects effort error errors essay exceed fair fans far farm farms fast
    fax fee fees ferry firm first fix floor flow for fore forest form forms forward fox free fur
    gangs gaps gas geese gene genes germ gets ghost gifts glass goats goes gown grass guess guns
    guts harm has hems hens her here hero hers hex hips his hiss hoax honor horn horns horse hose
    host hosts how hurry husk if ifs is ism issue issues jar jaw jest just keen kings kiss laps
    law laws less lesson lessons lets liar liars lips looks loots lose loser loss low lust lynx
    macs major mama manga maps marks marry mars mary mask masks mass massage meets mere merry
    mess message messages mirror miss missing mission mist more moss most musk must nor nose now
    oar oats of off offer offers office officer offices or os ox pair pairs pans par param params
    pars pass passes passing passion passport password past paw paws peer peers perm pets pics
    pins plus poor pores pos pose possible possibly post posts pots pref prefs press prism pros
    puff pups raw reef ref refs reuse rings rises risk roar roast room rooms roots rose row rows
    runs saw see seem seems seen sees sense session sessions sings sins sirs slow soar soon sore
    sorry sos staff star stars steps stiff stops store stores storm stuff suffer suffix suns surf
    swiss sworn tariff tars task tasks tax taxi tense term terms terror test tests themes there
    these things those tips tissue toast toes tore toss town traffic tree trees trips trust turf
    turn turns tusk urn us uses var vast verse virus war wars was wax won works worry worst wrong
    zero zips zoo zoom
";

/// More words, some from code, that Telex gives a tone and a marked letter, as `reset` is `rết`. The
/// English ones are in Webster's Second International, whose copyright has lapsed.
const LOOKALIKES: &str = "
    aaf aar aaru aarus aas afar afars ajar ajars ajax ajay akas amar amra anas anax apas ara aram
    aras arawa arawaks arawas arcas arusa arya aryas arzawas asa asak asan asta aswarm asway atas
    aura auras awafts awas awats aways awns aws baar baars baas bajans bajau bajaus bajra bajras
    bakas banas bangas bara baras barsac barway barways bawra bawras baws bayas beechs beef beefs
    beeks beens beeps beer beers bees beest befrets benes berefts beres berets berne bernes
    berserks beset bireme biremes bongos booms boron bosom bows boxworks cacas cajan cajans canas
    cara caranx caranxs caras caraway caraways carfax carfaxs carya caryas cawks caws cees cense
    censer censers cepes cere ceres cereus ceruse cetes chaas chafa chaja chajas chakas chamar
    changar changars changas chara characs charas charcas charkas chawans chawks chaws chayas
    cheeks cheeps cheer cheers cheets chekes cherem cherems chermes chertes chiefest chocos choops
    chows cocos comox comoxs congos conor conors coof cooms coons coops coro cows cuartas cwms
    dadaps dadas dados dads dadus damas danas dandas dands daracs daraf darafs darats dard dardan
    dardans dasya datas dauds dawns daws daywards ddif ddof dedos deeds deems deeps deers defend
    defends defer defers defuse demes dener denes denser densher denshers dere deref dereks deserts
    dids didst didus dienes difda difdas dird dirds dirfd diseme dodes dodos dokos donors dooks
    dooms doons dorad dorado dorados dorads dorsad dotos dowds dowf dowfs downs dowps dows duads
    dudeens duds duopods durene durenes dwarf dwarfs dws eecs eef eer eers eex ekes emes ense
    enserf enserfs ere eres erne ernes erse esne este euser exe execs exerts exes exserts gangas
    ganja ganjas gapas gara garas gasan gatas gaura gawks gawms gaws geeks gees geest geets genre
    genres geste ghooms giansar giansars goof goofs gooks goons goops goos goro gowf gowfs gowns
    guanas gws gyrene gyrenes haaf haafs hamsa hangar hangars hansa hara haram harfang harfangs
    harkas harpas hasan hasta hawks hawms haws hayas heer heers hemes herem herems heres hermes
    herne hernes herpes herse hexer hexers hexes homos honors hoofs hoofworm hoofworms hooks hoons
    hoops hoots hormos hows howso howtos hwas hwr ierne iernes irene irenes kafa kafas kafkas
    kaftas kajar kajars kakas kamas kanas kangas kansa kanwar kanwars kapas kara karma karmas kasa
    kasan kaska kaws keechs keeks keens keeps kermes khaja khajas khanjars kharaj kharajs kharuas
    khasa khayas kokos kongos koso kosong kotos kowtows laangs lamas lanas larnax larnaxs lasa
    latas laura lauras lawks lawns leechs leeks leeps leer leers lees leets lenes leres lesche
    letes lexer lierne liernes lieues locos loof loofs looms loons loops loos loro loros lows maams
    macaws mafura mafuras maja majas manas mangar mangars mangas mara marang marangs maras markas
    masa mawks mawps maws mayas meeks mense meres merse mese mesem mesne metes moios mojo mojos
    mokos momos mongos monos moof moons moops moor moorn moorns moors moos moost moots mormo mormos
    moro moron morong morongs morons moros morwong morwongs mowns mows mowts moxo moxos mwas naas
    naja najas nanas nangas napas nara nasa naws nawts nayar nayars neems neeps neer neers nees
    neets nese netes ngokos nieces nomos nooks noons noops nows nowts nws ofo ofos oof ooms oons
    oops orson otos owns ows oxworts paar paars pacas pakawas panax panaxs papas papaws para parang
    parangs paras parkas parma parmas parnas pasan pasang pasta patas pawks pawns pawpaws peeks
    peens peeps pees peres perfuse perjure perjures perse peruse peruser perusers peste petes
    phacas phanar phanars phasma phenes phonos photos pieces pierces pietes pirene pirenes pocos
    pomos pongos poof poofs pooks poons poops poors poots poros portos pows purana puranas puree
    purees pws pyrene pyrenes qere qeres quapaws quawks quaws queens queer queers queest queets
    quemes queues quiesce raja rajas ramas ranas rasa raws rayas reefs reeks reems reens rees reesk
    reest reets refer refers refuse refuser refusers rejerks remex remexs renegs renes reset resex
    resexs resue rexen rexens roof roofs rooks roons ruanas rwr rws rwx rwxr saans saas safar
    safars sakas samaj samajs samas sangar sangars sangas sansar sansars sapas sara saraf sarafs
    saran sarans saras sarawan sarawans sarna sarnas sarsa sarsar sarsars sarwan sarwans sarzans
    sasa sasan saura sawans sawns saws sayas secesh seechs seeks seens seeps seer seers semes sere
    seres sexern sexerns sirene sirenes socos sooks soons sowns sows sowts swarf swf swoms sworns
    swots swr sws taar taars taas tangas tapas tara taraf tarafs taras tarasc tarau tarfa tarfas
    tawas tawns taws tayra tayras teems teens teer temse temser temsers tereks tereu tereus termes
    terne ternes terse thanas thawns thaws theeks theets themer themers theres thooms thoos thoron
    thorons thoros thows thowts thujene thujenes tojson tokos tooks tooms toops toor topos torso
    towns tows toxon tramas trapas treens trienes trireme triremes triseme trocos troops troots
    trows tureen tureens tuwis twas twis usee vajra vajras vara varan varas varma varna vasa veens
    veeps veer veers vees venger vengers vepse vereks vermes verser versers verset vexer vexers
    vows waf wafs warf warfs waxs wcs wfa wfs wir wirs wis wks wofts woks wongs wons wops worm
    worms worn worns worts wots wouf woufs wowts wr wraf wrafs wrongs ws wur wurs wus wx xeres
";

pub fn contains(keys: &str) -> bool {
    holds(WORDS, keys)
}

/// Whether Telex turns this word into a Vietnamese one with a tone and a marked letter.
pub fn looks_vietnamese(keys: &str) -> bool {
    holds(LOOKALIKES, keys)
}

fn holds(words: &str, keys: &str) -> bool {
    words
        .split_ascii_whitespace()
        .any(|word| word.eq_ignore_ascii_case(keys))
}
