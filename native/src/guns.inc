if (m == "vk47") {
body.Profile("steel", .044f, .004f, -.06f, -.01f, .26f, -.01f, .26f, .05f, .2f, .062f, -.03f, .062f, -.06f, .04f)
                    .Profile("steel", .036f, .012f, -.05f, .055f, .16f, .055f, .15f, .082f, -.035f, .08f)
                    .Profile("wood", .034f, .009f, -.06f, .045f, -.33f, .012f, -.34f, -.095f, -.3f, -.1f, -.17f, -.035f, -.06f, -.012f)
                    .Profile("black", .036f, .004f, -.34f, .015f, -.355f, .012f, -.356f, -.096f, -.34f, -.098f)
                    .Profile("wood", .05f, .012f, .262f, -.008f, .45f, -.004f, .45f, .035f, .262f, .04f)
                    .Profile("wood", .036f, .012f, .27f, .048f, .43f, .045f, .43f, .072f, .27f, .076f)
                    .Profile("black", .03f, .008f, -.01f, -.008f, .038f, -.008f, .008f, -.118f, -.042f, -.108f)
                    .Tube("steel", .011f, .24f, 0, .022f, .56f).Tube("steel", .008f, .22f, 0, .056f, .54f).Tube("black", .016f, .05f, 0, .022f, .69f)
                    .Box("black", .014f, .075f, .018f, 0, .065f, -.64f).Box("black", .028f, .022f, .02f, 0, .092f, -.22f).Box("steel", .003f, .03f, .09f, .024f, .025f, -.11f);
                Trigger(body, .075f); Screws(body, .023f, 0, .01f, .11f, .012f, .22f, .02f);
                mag.Profile("steel", .028f, .006f, .105f, -.01f, .175f, -.01f, .19f, -.09f, .228f, -.165f, .268f, -.215f, .21f, -.245f, .168f, -.19f, .128f, -.105f)
                   .Profile("black", .032f, .001f, .13f, -.02f, .14f, -.02f, .205f, -.2f, .195f, -.205f);
                bolt.Box("steel", .028f, .012f, .012f, .034f, .045f, -.09f).Box("steel", .006f, .018f, .07f, .025f, .045f, -.08f);
                return {.72f, .094f, V2{.34f, -.02f}, V2{-.01f, -.055f}};
}
if (m == "cr4") {

                std::string furniture = id == "lynx" ? "green" : "tan";
                body.Profile("black", .042f, .004f, -.05f, -.02f, .09f, -.02f, .1f, .012f, .23f, .012f, .23f, .06f, -.05f, .06f)
                    .Profile("black", .038f, .004f, .1f, -.06f, .175f, -.06f, .17f, .012f, .095f, .012f)
                    .Tube("black", .019f, .16f, 0, .028f, -.13f)
                    .Profile("black", .036f, .007f, -.14f, .05f, -.3f, .048f, -.305f, -.085f, -.27f, -.09f, -.2f, -.01f, -.14f, .006f)
                    .Profile(furniture, .052f, .013f, .23f, -.012f, .47f, -.006f, .47f, .058f, .23f, .064f)
                    .Profile("black", .028f, .008f, -.008f, -.018f, .04f, -.018f, .006f, -.125f, -.042f, -.113f)
                    .Tube("steel", .01f, .2f, 0, .025f, .56f).Box("black", .012f, .06f, .016f, 0, .078f, -.43f).Box("black", .032f, .03f, .02f, 0, .082f, .01f)
                    .Tube("black", .022f, .07f, 0, .108f, .09f, 20).Box("black", .02f, .026f, .05f, 0, .078f, -.09f).Tube("glass", .018f, .004f, 0, .108f, .127f, 20).Tube("glass", .018f, .004f, 0, .108f, .053f, 20);
                for (int i = 0; i < 4; i++) for (float s : {-1.f, 1.f}) body.Box("black", .004f, .016f, .032f, s * .027f, .024f, -(.27f + i * .05f));
                if (!w.silenced) body.Tube("black", .022f, .13f, 0, .025f, .7f, 20);
                Rail(body, -.04f, .46f, .066f); Trigger(body, .065f); Screws(body, .022f, -.02f, .02f, .08f, .03f, .2f, .03f);
                mag.Profile("steel", .026f, .005f, .105f, -.055f, .17f, -.055f, .185f, -.15f, .205f, -.215f, .142f, -.228f, .12f, -.155f);
                bolt.Box("steel", .05f, .012f, .016f, 0, .055f, .045f).Box("steel", .004f, .02f, .06f, .023f, .032f, -.12f);
                return {w.silenced ? .66f : .77f, .108f, V2{.34f, -.02f}, V2{-.01f, -.065f}};
            
}
if (m == "bullpup") {

                std::string skin = id == "p50" ? "black" : id == "ax3" ? "green" : "tan";
                body.Profile(skin, .058f, .012f, -.34f, .06f, .2f, .065f, .3f, .03f, .3f, -.02f, .06f, -.025f, .05f, -.06f, -.08f, -.06f, -.34f, -.09f)
                    .Profile("black", .03f, .008f, -.01f, -.02f, .04f, -.02f, .012f, -.12f, -.036f, -.11f)
                    .Profile("black", .05f, .006f, -.355f, .065f, -.34f, .065f, -.34f, -.095f, -.355f, -.095f)
                    .Tube("steel", .01f, .2f, 0, .02f, .38f).Tube("black", .016f, .06f, 0, .02f, .47f)
                    .Box("black", .03f, .03f, .2f, 0, .085f, -.03f).Box("black", .02f, .03f, .03f, 0, .068f, .03f).Box("black", .02f, .03f, .03f, 0, .068f, -.1f);
                if (id == "ax3") body.Tube("black", .026f, .18f, 0, .12f, .03f, 20).Tube("glass", .024f, .004f, 0, .12f, .122f, 20);
                Trigger(body, .075f); Screws(body, .03f, -.2f, .01f, .12f, .02f, .22f, .02f);
                if (id == "p50") mag.Box("glass", .03f, .02f, .3f, 0, .075f, -.02f);
                else mag.Profile("steel", .026f, .005f, -.2f, -.06f, -.13f, -.06f, -.12f, -.19f, -.19f, -.2f);
                bolt.Box("steel", .02f, .012f, .03f, -.035f, .05f, -.1f);
                return {.5f, .1f, V2{.2f, -.03f}, V2{-.005f, -.06f}};
            
}
if (m == "lr50") {

                std::string stock = id == "sr7" ? "black" : id == "dsr" ? "tan" : "green";
                body.Profile(stock, .05f, .012f, -.34f, .04f, -.34f, -.1f, -.27f, -.11f, -.13f, -.05f, -.06f, -.055f, -.075f, -.12f, -.02f, -.125f, .045f, -.03f, .42f, -.022f, .44f, .028f, .16f, .03f, .05f, .05f, -.18f, .032f, -.2f, .055f, -.3f, .055f)
                    .Tube("steel", .022f, .28f, 0, .042f, .09f).Tube("steel", id == "sr7" ? .01f : .014f, .5f, 0, .042f, .66f).Tube("black", .022f, .08f, 0, .042f, .93f)
                    .Tube("black", .022f, .24f, 0, .12f, .06f, 20).Tube("black", .034f, .09f, 0, .12f, .22f, 20).Tube("black", .028f, .06f, 0, .12f, -.08f, 20)
                    .Tube("glass", .029f, .004f, 0, .12f, .266f, 20).Box("black", .02f, .05f, .02f, 0, .085f, -.01f).Box("black", .02f, .05f, .02f, 0, .085f, -.14f)
                    .Cyl("black", .012f, .012f, .03f, V3(0, .15f, -.07f)).Tube("black", .007f, .2f, -.028f, -.02f, .52f).Tube("black", .007f, .2f, .028f, -.02f, .52f);
                Trigger(body, .04f); Screws(body, .027f, 0, -.01f, .2f, 0, .36f, 0);
                mag.Profile("black", .032f, .004f, .06f, -.02f, .14f, -.02f, .14f, id == "dsr" ? -.17f : -.095f, .07f, id == "dsr" ? -.17f : -.095f);
                bolt.Tube("steel", .007f, .06f, .03f, .045f, 0).Cyl("steel", .007f, .007f, .06f, V3(.05f, .025f, 0), V3(0, 0, -1)).Ball("steel", .017f, V3(.078f, .008f, 0));
                return {.98f, .12f, V2{.3f, -.035f}, V2{-.04f, -.07f}};
            
}
if (m == "smg") {

                std::string skin = id == "ump" ? "tan" : "black";
                body.Profile(skin, .048f, .01f, -.07f, -.012f, .24f, -.012f, .25f, .055f, -.05f, .06f, -.07f, .04f)
                    .Profile("black", .03f, .008f, -.01f, -.01f, .04f, -.01f, .012f, -.12f, -.038f, -.11f)
                    .Profile("steel", .024f, .003f, -.07f, .045f, -.24f, .045f, -.25f, -.07f, -.23f, -.07f, -.22f, .022f, -.07f, .018f)
                    .Tube("black", .017f, .1f, 0, .025f, .29f).Tube("steel", .008f, .06f, 0, .025f, .36f)
                    .Profile("black", .028f, .004f, .19f, -.012f, .235f, -.012f, .225f, -.085f, .195f, -.08f)
                    .Box("black", .028f, .03f, .03f, 0, .082f, .02f).Box("black", .012f, .035f, .012f, 0, .08f, -.21f);
                Rail(body, -.04f, .2f, .064f); Trigger(body, .06f); Screws(body, .025f, 0, .02f, .18f, .02f);
                mag.Profile(id == "ump" ? "black" : "steel", id == "ump" ? .032f : .026f, .004f, .085f, -.012f, .135f, -.012f, .148f, -.2f, .102f, -.205f);
                bolt.Box("steel", .028f, .014f, .014f, -.032f, .042f, -.15f);
                return {.39f, .095f, V2{.2f, -.055f}, V2{-.01f, -.06f}};
            
}
if (m == "shotgun") {
body.Profile("steel", .046f, .009f, -.07f, -.02f, .17f, -.02f, .17f, .055f, -.02f, .06f, -.07f, .035f)
                    .Profile(id == "auto12" ? "tan" : "black", .038f, .01f, -.07f, .035f, -.34f, 0, -.35f, -.11f, -.3f, -.115f, -.15f, -.05f, -.07f, -.022f)
                    .Tube("steel", .016f, .48f, 0, .038f, .41f).Tube("steel", .014f, .42f, 0, .002f, .38f).Box("black", .05f, .06f, .02f, 0, .02f, -.56f).Ball("brass", .006f, V3(0, .062f, -.63f));
                Trigger(body, .04f); Screws(body, .024f, 0, .01f, .11f, .01f);
                if (id == "auto12") mag.Profile("black", .036f, .006f, .09f, -.02f, .17f, -.02f, .18f, -.15f, .1f, -.16f);
                else mag.Tube("brass", .011f, .05f, .03f, -.005f, .05f);
                bolt.Profile("black", .052f, .014f, .25f, -.028f, .41f, -.028f, .41f, .02f, .25f, .02f);
                for (int i = 0; i < 5; i++) bolt.Box("steel", .055f, .03f, .006f, 0, -.004f, -(.27f + i * .03f));
                return {.66f, .065f, V2{.33f, -.02f}, V2{-.05f, -.055f}};
}
if (m == "lmg") {
body.Profile("black", .075f, .012f, -.12f, -.03f, .24f, -.03f, .24f, .07f, -.1f, .075f, -.12f, .05f)
                    .Profile("black", .045f, .012f, -.12f, .05f, -.38f, .03f, -.39f, -.1f, -.35f, -.105f, -.2f, -.035f, -.12f, -.02f)
                    .Profile("black", .03f, .008f, -.04f, -.028f, .01f, -.028f, -.02f, -.135f, -.07f, -.125f)
                    .Profile("green", .065f, .016f, .24f, -.02f, .46f, -.014f, .46f, .045f, .24f, .055f)
                    .Tube("steel", .016f, .34f, 0, .02f, .62f).Tube("black", .022f, .08f, 0, .02f, .82f).Box("black", .014f, .06f, .016f, 0, .07f, -.7f)
                    .Box("black", .02f, .05f, .14f, 0, .11f, -.1f).Tube("black", .008f, .24f, -.04f, -.04f, .55f).Tube("black", .008f, .24f, .04f, -.04f, .55f);
                Rail(body, -.08f, .22f, .082f); Trigger(body, .04f, -.02f); Screws(body, .039f, -.08f, .02f, .1f, .03f, .2f, .02f);
                mag.Box("green", .09f, .12f, .11f, -.01f, -.1f, -.13f).Box("brass", .02f, .012f, .09f, -.04f, -.035f, -.13f);
                bolt.Box("steel", .03f, .014f, .03f, .05f, .03f, -.02f);
                return {.87f, .14f, V2{.36f, -.03f}, V2{-.04f, -.08f}};
}
if (m == "tk9") {
body.Profile("black", .036f, .007f, -.07f, -.01f, .17f, -.01f, .17f, .042f, -.07f, .046f)
                    .Profile("black", .03f, .008f, -.015f, -.008f, .032f, -.008f, .005f, -.11f, -.045f, -.1f)
                    .Tube("steel", .009f, .09f, 0, .02f, .21f).Box("black", .006f, .016f, .012f, 0, .054f, -.15f).Box("black", .02f, .016f, .016f, 0, .054f, .05f);
                Trigger(body, .065f); Screws(body, .019f, -.04f, .02f, .12f, .02f);
                mag.Profile("steel", .024f, .004f, .1f, -.01f, .14f, -.01f, .16f, id == "mac" ? -.2f : -.14f, .118f, id == "mac" ? -.205f : -.145f);
                bolt.Box("steel", .026f, .012f, .03f, -.025f, .038f, -.02f);
                return {.26f, .06f, V2{.09f, -.05f}, V2{-.01f, -.055f}};
}
if (m == "p9" || m == "magnum") {

                V2 twoHand = V2{-.02f, -.085f};
                if (m == "magnum")
                {
                    body.Profile("black", .034f, .009f, -.03f, .02f, .05f, .01f, .05f, -.03f, .015f, -.035f, -.02f, -.14f, -.08f, -.128f, -.05f, -.02f)
                        .Profile("steel", .032f, .004f, -.05f, .02f, .09f, .02f, .09f, .072f, -.02f, .075f)
                        .Tube("steel", .028f, .075f, 0, .036f, .035f, 6).Profile("steel", .024f, .006f, .09f, .03f, .28f, .03f, .28f, .068f, .09f, .072f).Box("black", .006f, .016f, .02f, 0, .08f, -.27f);
                    Trigger(body, .045f);
                    mag.Tube("brass", .008f, .02f, .022f, .045f, -.008f);
                    bolt.Box("steel", .01f, .03f, .02f, 0, .08f, .045f);
                    return {.29f, .082f, twoHand, V2{-.045f, -.075f}};
                }
                body.Profile("black", .03f, .007f, -.04f, .012f, .135f, .012f, .135f, -.01f, .05f, -.012f, .035f, -.03f, .012f, -.03f, -.018f, -.125f, -.068f, -.115f, -.04f, -.012f);
                Trigger(body, .035f, .012f); Screws(body, .016f, -.02f, -.03f);
                mag.Profile("steel", .032f, .003f, -.018f, -.118f, -.066f, -.108f, -.07f, id == "twin" ? -.19f : -.128f, -.022f, id == "twin" ? -.2f : -.138f);
                bolt.Profile("steel", .032f, .006f, -.045f, .012f, .145f, .012f, .145f, .05f, .13f, .058f, -.045f, .058f).Box("black", .022f, .012f, .012f, 0, .064f, .035f).Box("black", .006f, .012f, .01f, 0, .064f, -.135f);
                for (int i = 0; i < 4; i++) bolt.Box("black", .034f, .03f, .004f, 0, .034f, .03f - i * .009f);
                return {.16f, .068f, twoHand, V2{-.035f, -.065f}};
            
}
if (m == "knife") {
body.Profile("steel", .006f, .0025f, .03f, -.012f, .19f, -.01f, .235f, .03f, .17f, .024f, .03f, .026f)
                    .Profile("black", .024f, .004f, .015f, -.028f, .032f, -.028f, .032f, .04f, .015f, .04f)
                    .Profile("black", .024f, .009f, -.1f, -.014f, .015f, -.016f, .015f, .026f, -.1f, .022f);
                Screws(body, .012f, -.07f, .004f, -.02f, .005f);
                return {.2f, .03f, V2{}, V2{-.045f, 0}};
}
